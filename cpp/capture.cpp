#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Storage.Streams.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include "probe.h"
#include "core/frame.h"
#include <QElapsedTimer>
#include <QScopeGuard>
#include <mutex>
#include <list>

using namespace winrt;
using namespace winrt::Windows::Graphics::Capture;
using namespace winrt::Windows::Graphics::DirectX;
using namespace winrt::Windows::Graphics::Imaging;

namespace {
struct Apartment {
    Apartment() { init_apartment(); }
    ~Apartment() { uninit_apartment(); }
};

// Keep a small number of inert window bindings, never sessions or surfaces.
// Creating a fresh capture item on every tick grows the native handle count
// on some Windows builds. The Closed callback never touches the cache itself.
struct Binding {
    HWND hwnd;
    DWORD pid,thread;
    quint64 creation;
    std::shared_ptr<std::atomic_bool> closed=std::make_shared<std::atomic_bool>(false);
    GraphicsCaptureItem item{nullptr};
    GraphicsCaptureItem::Closed_revoker subscription;
    Binding(HWND window,DWORD process,DWORD tid,quint64 started)
        :hwnd(window),pid(process),thread(tid),creation(started) {
        auto factory=get_activation_factory<GraphicsCaptureItem,IGraphicsCaptureItemInterop>();
        check_hresult(factory->CreateForWindow(hwnd,guid_of<GraphicsCaptureItem>(),put_abi(item)));
        subscription=item.Closed(auto_revoke,[flag=closed](auto const&,auto const&){flag->store(true);});
    }
};

std::mutex gate;
std::list<Binding>& cache() {
    static std::list<Binding> bindings;
    return bindings;
}
Binding& bindWindow(HWND hwnd,quint64 creation) {
    auto& bindings=cache();
    DWORD pid=0;
    DWORD tid=GetWindowThreadProcessId(hwnd,&pid);
    require(tid && pid,"invalid target");
    bindings.remove_if([](const Binding& b){return b.closed->load();});
    for(auto it=bindings.begin();it!=bindings.end();++it) {
        if(it->hwnd!=hwnd || it->pid!=pid || it->thread!=tid || it->creation!=creation)continue;
        bindings.splice(bindings.begin(),bindings,it);
        return bindings.front();
    }
    if(bindings.size()>=8)bindings.pop_back();
    return bindings.emplace_front(hwnd,pid,tid,creation);
}
}

void tl::releaseWindowBindings() {
    std::lock_guard lock(gate);
    cache().clear();
}

// Both callers supply a restrictive guard. The M0 entry point remains self-only.
static void readWindow(quintptr id, const FrameHandler& consume, int count,
                       QJsonObject* stats,const tl::Guard& permit,quint64 creation=0) {
    QElapsedTimer timer;
    timer.start();
    Apartment apartment;
    auto hwnd = reinterpret_cast<HWND>(id);
    std::lock_guard lock(gate);
    require(permit(),"fixture only");
    static const bool supported=GraphicsCaptureSession::IsSupported();
    require(supported, "WGC unavailable");
    auto& binding=bindWindow(hwnd,creation);
    const auto allowed=[&]{return !binding.closed->load() && permit();};
    require(allowed(),"expired");
    auto item=binding.item;
    if(stats) stats->insert("target_ms",timer.elapsed());
    const auto initial=item.Size();
    require(initial.Width>0 && initial.Height>0 && qint64(initial.Width)*initial.Height<=16777216,"frame size");
    // Only the device is shared. The session and its textures end with the ticket.
    static com_ptr<ID3D11Device> gpu;
    static com_ptr<::IInspectable> inspectable;
    if(gpu && FAILED(gpu->GetDeviceRemovedReason())){
        inspectable=nullptr;
        gpu=nullptr;
    }
    if(!gpu)check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
        gpu.put(), nullptr, nullptr));
    com_ptr<ID3D11DeviceContext> context;
    gpu->GetImmediateContext(context.put());
    auto flush=qScopeGuard([&]{context->ClearState();context->Flush();});
    if(!inspectable)check_hresult(CreateDirect3D11DeviceFromDXGIDevice(gpu.as<IDXGIDevice>().get(), inspectable.put()));
    if(stats) stats->insert("device_ready_ms",timer.elapsed());
    auto pool = Direct3D11CaptureFramePool::CreateFreeThreaded(
        inspectable.as<Direct3D11::IDirect3DDevice>(), DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, item.Size());
    auto session = pool.CreateCaptureSession(item);
    auto cleanup=qScopeGuard([&]{
        try {session.Close();}catch(...){}
        try {pool.Close();}catch(...){}
    });
    session.IsCursorCaptureEnabled(false);
    auto ready = std::make_shared<handle>(CreateEventW(nullptr,FALSE,FALSE,nullptr));
    require(bool(*ready),"frame event");
    auto revoke = pool.FrameArrived(auto_revoke,[ready](auto const&,auto const&){ SetEvent(ready->get()); });
    require(allowed(),"expired");
    session.StartCapture();
    if(stats) stats->insert("session_ready_ms",timer.elapsed());
    com_ptr<ID3D11Texture2D> staging;
    for (int n=0; n<count; ++n) {
        Direct3D11CaptureFrame frame{nullptr};
        auto deadline=GetTickCount64()+(n==0?6000:3000);
        while (!(frame=pool.TryGetNextFrame())) {
            auto now=GetTickCount64();
            require(allowed(),"expired");
            require(now<deadline,"frame wait");
            auto wait=WaitForSingleObject(ready->get(),DWORD(std::min<ULONGLONG>(250,deadline-now)));
            require(wait==WAIT_TIMEOUT || wait==WAIT_OBJECT_0,"event error");
        }
        require(allowed(),"expired");
        if(n==0 && stats) stats->insert("arrived_ms",timer.elapsed());
        require(bool(frame), "WGC timeout");
        auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> src;
        check_hresult(access->GetInterface(__uuidof(ID3D11Texture2D), src.put_void()));
        D3D11_TEXTURE2D_DESC d{};
        src->GetDesc(&d);
        require(d.Width == initial.Width && d.Height == initial.Height && d.Width == item.Size().Width && d.Height == item.Size().Height, "fixture resized");
        require(d.Width == frame.ContentSize().Width && d.Height == frame.ContentSize().Height, "size changed");
        d.Usage = D3D11_USAGE_STAGING;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        d.BindFlags = d.MiscFlags = 0;
        if (!staging) check_hresult(gpu->CreateTexture2D(&d, nullptr, staging.put()));
        context->CopyResource(staging.get(), src.get());
        D3D11_MAPPED_SUBRESOURCE map{};
        check_hresult(context->Map(staging.get(), 0, D3D11_MAP_READ, 0, &map));
        QImage image = QImage(static_cast<uchar*>(map.pData), d.Width, d.Height, map.RowPitch, QImage::Format_RGB32).copy();
        context->Unmap(staging.get(), 0);
        frame.Close();
        require(!image.isNull(), "empty image");
        require(allowed(),"expired");
        consume(std::move(image), timer.elapsed());
        timer.restart();
    }
    revoke.revoke();
}

void captureSeries(quintptr id,const FrameHandler& consume,int count,QJsonObject* stats) {
    readWindow(id,consume,count,stats,[id]{
        auto hwnd=reinterpret_cast<HWND>(id);
        DWORD pid=0;
        GetWindowThreadProcessId(hwnd,&pid);
        return pid==GetCurrentProcessId() && IsWindowVisible(hwnd) && !IsIconic(hwnd);
    });
}

static QString recognizeText(const QImage& image,bool compact) {
    Apartment apartment;
    winrt::Windows::Storage::Streams::DataWriter writer;
    writer.WriteBytes(array_view<const uint8_t>(image.constBits(), image.constBits()+image.sizeInBytes()));
    auto bitmap = SoftwareBitmap::CreateCopyFromBuffer(writer.DetachBuffer(),
        BitmapPixelFormat::Bgra8, image.width(), image.height(), BitmapAlphaMode::Ignore);
    QString result;
    for (auto tag : {L"en-US", L"zh-Hans-CN"}) {
        auto engine = winrt::Windows::Media::Ocr::OcrEngine::TryCreateFromLanguage(winrt::Windows::Globalization::Language(tag));
        require(bool(engine), "install English and Simplified Chinese OCR");
        auto words = engine.RecognizeAsync(bitmap).get().Text();
        auto line=QString::fromWCharArray(words.c_str()).trimmed();
        if(compact || QString::fromWCharArray(tag).startsWith("zh")) line.remove(' ');
        if(!line.isEmpty() && !result.contains(line)) result += line + "\n";
    }
    return result;
}

QString recognize(const QImage& image) {return recognizeText(image,true);}

tl::Result tl::grab(const Ticket& ticket,const Fingerprint& previous) {
    try {
        QImage image;
        auto allowed=[&]{return ticket.active();};
        readWindow(ticket.target.hwnd,[&](QImage frame,qint64){image=std::move(frame);},1,nullptr,allowed,ticket.target.created);
        return processImage(std::move(image),ticket.rule.masks,previous,allowed,
                            [](const QImage& f){return recognizeText(f,false);});
    } catch(...) {
        return {ticket.current && ticket.current->load()==ticket.generation ?
            Outcome::CaptureError:Outcome::Cancelled};
    }
}
