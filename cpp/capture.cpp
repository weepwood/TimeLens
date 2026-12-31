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
#include <QElapsedTimer>

using namespace winrt;
using namespace winrt::Windows::Graphics::Capture;
using namespace winrt::Windows::Graphics::DirectX;
using namespace winrt::Windows::Graphics::Imaging;

namespace {
struct Apartment {
    Apartment() { init_apartment(); }
    ~Apartment() { uninit_apartment(); }
};
}

void captureSeries(quintptr id, const FrameHandler& consume, int count, QJsonObject* stats) {
    QElapsedTimer timer;
    timer.start();
    Apartment apartment;
    auto hwnd = reinterpret_cast<HWND>(id);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    require(pid == GetCurrentProcessId() && IsWindowVisible(hwnd) && !IsIconic(hwnd), "fixture only");
    require(GraphicsCaptureSession::IsSupported(), "WGC unavailable");
    auto factory = get_activation_factory<GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
    GraphicsCaptureItem item{nullptr};
    check_hresult(factory->CreateForWindow(hwnd, guid_of<GraphicsCaptureItem>(), put_abi(item)));
    if(stats) stats->insert("target_ms",timer.elapsed());
    com_ptr<ID3D11Device> gpu;
    com_ptr<ID3D11DeviceContext> context;
    check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
        gpu.put(), nullptr, context.put()));
    com_ptr<::IInspectable> inspectable;
    check_hresult(CreateDirect3D11DeviceFromDXGIDevice(gpu.as<IDXGIDevice>().get(), inspectable.put()));
    if(stats) stats->insert("device_ready_ms",timer.elapsed());
    auto pool = Direct3D11CaptureFramePool::CreateFreeThreaded(
        inspectable.as<Direct3D11::IDirect3DDevice>(), DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, item.Size());
    auto session = pool.CreateCaptureSession(item);
    session.IsCursorCaptureEnabled(false);
    auto ready = std::make_shared<handle>(CreateEventW(nullptr,FALSE,FALSE,nullptr));
    require(bool(*ready),"frame event");
    auto revoke = pool.FrameArrived(auto_revoke,[ready](auto const&,auto const&){ SetEvent(ready->get()); });
    session.StartCapture();
    if(stats) stats->insert("session_ready_ms",timer.elapsed());
    com_ptr<ID3D11Texture2D> staging;
    for (int n=0; n<count; ++n) {
        Direct3D11CaptureFrame frame{nullptr};
        auto deadline=GetTickCount64()+(n==0?6000:3000);
        while (!(frame=pool.TryGetNextFrame())) {
            auto now=GetTickCount64();
            require(IsWindowVisible(hwnd) && !IsIconic(hwnd),"hidden target");
            require(now<deadline,"frame wait");
            auto wait=WaitForSingleObject(ready->get(),DWORD(std::min<ULONGLONG>(250,deadline-now)));
            require(wait==WAIT_TIMEOUT || wait==WAIT_OBJECT_0,"event error");
        }
        require(IsWindowVisible(hwnd) && !IsIconic(hwnd),"hidden target");
        if(n==0 && stats) stats->insert("arrived_ms",timer.elapsed());
        require(bool(frame), "WGC timeout");
        auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> src;
        check_hresult(access->GetInterface(__uuidof(ID3D11Texture2D), src.put_void()));
        D3D11_TEXTURE2D_DESC d{};
        src->GetDesc(&d);
        require(d.Width == item.Size().Width && d.Height == item.Size().Height, "fixture resized");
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
        consume(std::move(image), timer.elapsed());
        timer.restart();
    }
    session.Close();
    revoke.revoke();
    pool.Close();
}

QString recognize(const QImage& image) {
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
        result += QString::fromWCharArray(words.c_str()).remove(' ') + "\n";
    }
    return result;
}
