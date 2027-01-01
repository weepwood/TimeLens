#include "probe.h"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QPainter>
#include <QTimer>
#include <QFile>
#include <QDir>
#include <QElapsedTimer>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QScopeGuard>
#include <future>
#include <algorithm>
#include <windows.h>
#include <appmodel.h>
#include <winrt/Windows.Storage.h>
#include <cstdio>

static QByteArray maskAndHash(QImage& image) {
    QPainter painter(&image);
    painter.fillRect(0,image.height()*3/4,image.width(),image.height(),Qt::black);
    painter.end();
    return QCryptographicHash::hash(QByteArrayView(reinterpret_cast<const char*>(image.constBits()),
        image.sizeInBytes()),QCryptographicHash::Sha256);
}

static QJsonObject run(quintptr id, QByteArray mode) {
    QJsonObject result;
    try {
        if(mode=="--compare" || mode=="--stress") return benchmark(id,mode=="--compare");
        if(mode=="--resources") {
            winrt::init_apartment();
            auto close=qScopeGuard([]{winrt::uninit_apartment();});
            QImage bitmap;
            for(auto part:{"capture","ocr"}) {
                QJsonArray counters;
                for(int i=0;i<(QByteArray(part)=="capture"?60:14);++i){
                    if(QByteArray(part)=="capture")captureSeries(id,[&](QImage image,qint64){
                        maskAndHash(image);bitmap=std::move(image);
                    },1);
                    else require(!recognize(bitmap).isEmpty(),"ocr");
                    Sleep(60);
                    DWORD handles=0;
                    require(GetProcessHandleCount(GetCurrentProcess(),&handles),"handles");
                    counters.append(int(handles));
                }
                result[part]=counters;
                if(QByteArray(part)=="capture")
                    require(counters.last().toInt()-counters.at(9).toInt()<25,"WGC handle drift");
            }
            result["pass"]=true;
            return result;
        }
        QElapsedTimer timer;
        QImage image;
        QByteArray digest;
        QList<qint64> warm;
        captureSeries(id, [&](QImage frame, qint64 ms) {
            auto sample = frame.pixelColor(frame.width()/8,frame.height()*9/10);
            require(sample.red()>220 && sample.green()<230 && sample.blue()<220, "missing private fixture");
            auto hash = maskAndHash(frame);
            require(frame.pixelColor(frame.width()/8,frame.height()*9/10)==QColor(Qt::black),"mask");
            if (image.isNull()) {
                result["capture_ms"] = ms;
                digest = hash;
                image = std::move(frame);
            } else {
                require(hash==digest, "duplicate WGC frame");
                warm.append(ms);
            }
        },10,&result);
        require(warm.size()==9, "warm sample count");
        std::sort(warm.begin(),warm.end());
        result["warm_median_ms"] = warm[4];
        result["warm_max_ms"] = warm.last();
        result["width"] = image.width();
        result["height"] = image.height();
        QImage second = image;
        QPainter p(&second);
        p.fillRect(40,40,50,50,Qt::red);
        p.end();
        require(maskAndHash(second)!=digest,"changed frame");
        result["mask_duplicate_change"] = true;
        timer.start();
        auto text = recognize(image);
        result["ocr_ms"] = timer.restart();
        require(text.contains("TIMELENS",Qt::CaseInsensitive) && text.contains("时光机"),"OCR tokens");
        require(!text.contains("PRIVATE",Qt::CaseInsensitive) && !text.contains("9382"),"redaction");
        result["bilingual"] = true;
        result["cipher"] = verifyVault(image,text);
        result["vault_ms"] = timer.elapsed();
        result["pass"] = true;
    } catch (const std::exception& e) {
        result["error"] = e.what();
    } catch (...) {
        result["error"] = "WinRT exception";
    }
    return result;
}

int timelineTest(QGuiApplication&);
int main(int argc, char** argv) {
    if(argc==2 && QByteArray(argv[1])=="--vault") {
        QCoreApplication app(argc,argv);
        try {
            QImage image(240,100,QImage::Format_RGB32);
            image.fill(Qt::blue);
            std::puts(verifyVault(image,"TIMELENS 个人电脑时光机").toUtf8().constData());
            return 0;
        } catch(const std::exception& e) { qCritical() << e.what(); return 1; }
    }
    UINT32 length = 0;
    bool packaged = GetCurrentPackageFullName(&length,nullptr)==ERROR_INSUFFICIENT_BUFFER;
    QByteArray mode=argc==2?argv[1]:"";
    if (!packaged && mode!="--resources" && mode!="--compare" && mode!="--stress" && mode!="--probe" && mode!="--scroll" && mode!="--compat") {
        qInfo() << "Use --vault, --probe, --resources, --compat, --scroll, --stress or --compare (captures only its own synthetic window)";
        return 2;
    }
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    QGuiApplication app(argc,argv);
    if(mode=="--scroll") return timelineTest(app);
    QQmlApplicationEngine engine;
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty()) return 2;
    auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (!window) return 2;
    if(mode=="--compare") {
        window->raise();
        window->requestActivate();
    }
    std::future<QJsonObject> task;
    QTimer poll;
    QJsonObject info{{"qt",qVersion()},{"packaged",packaged}};
    auto finish = [&](QJsonObject report) {
        for(auto it=info.begin(); it!=info.end(); ++it) report.insert(it.key(),it.value());
        auto json = QJsonDocument(report).toJson(QJsonDocument::Compact);
        std::puts(json.constData());
        if(packaged) {
            auto local=winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path();
            QDir dir(QString::fromWCharArray(local.c_str()));
            QFile file(dir.filePath("TimeLensQtProbe.json"));
            if(!file.open(QIODevice::WriteOnly|QIODevice::NewOnly) || file.write(json)!=json.size()) {
                app.exit(3);
                return;
            }
        }
        app.exit(report.value("pass").toBool()?0:1);
    };
    int visibilityPhase=0;
    int step = 0;
    QObject::connect(&poll,&QTimer::timeout,&app,[&] {
        if(task.valid()) {
            if(task.wait_for(std::chrono::seconds(0))==std::future_status::ready) finish(task.get());
            return;
        }
        if(mode=="--compat" && visibilityPhase<3) {
            if(visibilityPhase==0) window->showMinimized();
            else {
                const auto id=quintptr(window->winId());
                bool rejected=std::async(std::launch::async,[id]{
                    try { captureSeries(id,[](QImage,qint64){},1); }
                    catch(const std::runtime_error& e) {return QByteArray(e.what())=="fixture only";}
                    catch(...) {}
                    return false;
                }).get();
                if(!rejected) {finish({{"error","visibility gate"}});return;}
                info[visibilityPhase==1?"minimized_rejected":"hidden_rejected"]=true;
                if(visibilityPhase==1) window->hide();
                else window->showNormal();
            }
            ++visibilityPhase;
            return;
        }
        const int targets[]={0,50000,99999};
        int actual=window->property("actual").toInt();
        int live=window->property("delegates").toInt();
        info["peak_delegates"]=qMax(info["peak_delegates"].toInt(),live);
        if(!window->isExposed() || live<1 || live>100 || actual<0 ||
           actual!=targets[step] || window->property("position").toInt()!=targets[step]) {
            info["actual"]=actual;
            finish({{"error","QML viewport"}});
            return;
        }
        if(++step<3) QMetaObject::invokeMethod(window,"jump",Q_ARG(int,targets[step]));
        else {
            info["rows"]=100000;
            task=std::async(std::launch::async,run,quintptr(window->winId()),mode);
            poll.setInterval(25);
        }
    });
    poll.start(450);
    return app.exec();
}
