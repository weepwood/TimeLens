#include "probe.h"
#include "core/capture_thread.h"
#include <QApplication>
#include <QWidget>
#include <QWindow>
#include <QThread>
#include <QElapsedTimer>
#include <QDebug>
#include <QPainter>
#include <QJsonDocument>
#include <QJsonArray>
#include <QScopeGuard>
#include <future>
#include <windows.h>
#include <psapi.h>
#include <roapi.h>

namespace {
// This probe uses captureSeries' self-process restriction and only solid test
// colours. Its windows never take keyboard focus. There is no database.
class Swatch final: public QWidget {
public:
    QColor ink;
    bool painted=false;
    explicit Swatch(int i):ink(QColor::fromHsv((i*137)%360,208,204)) {
        setWindowFlags(Qt::Window|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setWindowTitle("TimeLens · local graphics check");
        setFixedSize(192,128);
        move(32+(i%4)*200,48+((i/4)%3)*136);
        show();
        QElapsedTimer ready;ready.start();
        while((!painted || !windowHandle() || !windowHandle()->isExposed() || ready.elapsed()<200)
               && ready.elapsed()<3000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents,10);
            QThread::msleep(10);
        }
        require(painted && windowHandle() && windowHandle()->isExposed(),"fixture not exposed");
    }
    void paintEvent(QPaintEvent*)override{ QPainter p(this); p.fillRect(rect(),ink);painted=true; }
};
DWORD handles() {
    DWORD value=0;
    require(GetProcessHandleCount(GetCurrentProcess(),&value),"counter");
    return value;
}
void sample(tl::CaptureThread& capture,Swatch& sheet) {
    auto id=quintptr(sheet.winId());
    auto ink=sheet.ink;
    auto task=capture.submit([id,ink]{
        captureSeries(id,[ink](QImage img,qint64) {
            auto pixel=img.pixelColor(img.width()/2,img.height()/2);
            if(qAbs(pixel.red()-ink.red())>15 || qAbs(pixel.green()-ink.green())>15 || qAbs(pixel.blue()-ink.blue())>15)
                qCritical()<<"synthetic expected"<<ink.name()<<"actual"<<pixel.name();
            require(qAbs(pixel.red()-ink.red())<=15 && qAbs(pixel.green()-ink.green())<=15 &&
                    qAbs(pixel.blue()-ink.blue())<=15,"unexpected target pixels");
        },1);
    });
    while(task.wait_for(std::chrono::milliseconds(4))!=std::future_status::ready)
        QCoreApplication::processEvents(QEventLoop::AllEvents,10);
    task.get();
}
}
int main(int argc,char**argv){
    if(FAILED(RoInitialize(RO_INIT_SINGLETHREADED)))return 2;
    auto done=qScopeGuard([]{RoUninitialize();});
    QApplication app(argc,argv);
    QElapsedTimer clock;clock.start();
    const bool marathon=app.arguments().contains("--marathon");
    const bool extended=marathon || app.arguments().contains("--long");
    const int targets=app.arguments().contains("--many")?12:4;
    try {
        const auto args=app.arguments();
        const int option=args.indexOf("--paced-minutes");
        const int minutes=option<0?0:args.value(option+1).toInt();
        require(option<0 || (!extended && minutes>=1 && minutes<=4320 &&
                args.count("--paced-minutes")==1),"expected 1..4320 minutes without --long or --marathon");
        // Cold bindings exceed the LRU capacity. Destroy all and try the stale HWND.
        tl::CaptureThread capture;
        std::vector<std::unique_ptr<Swatch>> windows;
        for(int i=0;i<10;++i) {
            windows.emplace_back(std::make_unique<Swatch>(i));
            sample(capture,*windows.back());
        }
        auto old=quintptr(windows.back()->winId());
        windows.clear();
        QCoreApplication::processEvents();
        auto deny=capture.submit([old]{
            try{captureSeries(old,[](QImage,qint64){},1);}
            catch(const std::runtime_error& e){return QByteArray(e.what())=="fixture only";}
            return false;
        });
        require(deny.get(),"closed target accepted");
        for(int i=0;i<targets;++i)windows.emplace_back(std::make_unique<Swatch>(10+i));
        for(auto& w:windows)sample(capture,*w);
        const int frames=minutes?minutes*12:marathon?20000:extended?2000:60;
        const int interval=minutes?12:marathon?250:extended?50:5;
        QElapsedTimer pacing;
        pacing.start();
        QJsonArray counters;
        DWORD baseline=0,peak=0,last=0;
        for(int i=1;i<=frames;++i) {
            if(minutes) {
                // Never burst to catch up after suspend or a stalled desktop.
                while(pacing.elapsed()<5000) {
                    QCoreApplication::processEvents(QEventLoop::AllEvents,20);
                    QThread::msleep(25);
                }
                require(pacing.restart()<10000,"sampling interrupted");
            }
            sample(capture,*windows[i%targets]);
            if(i%interval && !(minutes && i==1))continue;
            QThread::msleep(90);
            last=handles();
            if(!baseline)baseline=last;
            peak=qMax(peak,last);
            PROCESS_MEMORY_COUNTERS mem{sizeof(mem)};
            require(GetProcessMemoryInfo(GetCurrentProcess(),&mem,sizeof(mem)),"memory");
            counters.append(QJsonObject{{"frame",i},{"handles",int(last)},{"working_set",qint64(mem.WorkingSetSize)},
              {"peak",qint64(mem.PeakWorkingSetSize)},{"elapsed_ms",clock.elapsed()}});
            if(extended)qInfo()<<"verified"<<i<<"handles"<<last;
            if(minutes) {
                qInfo().noquote()<<QJsonDocument(counters.last().toObject()).toJson(QJsonDocument::Compact);
                require(peak<baseline+50,"handle limit exceeded");
            }
        }
        const bool pass=last<baseline+32 && peak<baseline+50;
        QJsonObject report{{"counts",counters},{"closed_rejected",true},{"targets",targets},
            {"frames",frames},{"pass",pass},{"elapsed_ms",clock.elapsed()}};
        qInfo().noquote()<<QJsonDocument(report).toJson(QJsonDocument::Compact);
        return pass?0:1;
    }catch(const std::exception& e){qCritical()<<"probe failed"<<e.what();return 1;}
    catch(...){qCritical()<<"graphics call failed";return 1;}
}
