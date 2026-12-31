#include "probe.h"
#include <windows.h>
#include <psapi.h>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QProcess>
#include <QBuffer>
#include <QPainter>
#include <QJsonArray>
#include <QCryptographicHash>

static QJsonObject resources() {
    PROCESS_MEMORY_COUNTERS_EX mem{};
    DWORD handles=0;
    require(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof(mem))
        && GetProcessHandleCount(GetCurrentProcess(),&handles),"counters");
    return {{"private_kib",qint64(mem.PrivateUsage/1024)},{"working_kib",qint64(mem.WorkingSetSize/1024)},
        {"handles",int(handles)},{"gdi",int(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS))}};
}

QJsonObject benchmark(quintptr id,bool compare) {
    QJsonObject report;
    QJsonArray native, legacy, counters, sessions;
    QProcess go;
    if(compare) {
        go.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a){a->flags |= CREATE_NO_WINDOW;});
        go.start(QCoreApplication::applicationDirPath()+"/GoProbe.exe",{"-test.run=^TestQtFixture$"});
        require(go.waitForStarted(),"Go baseline missing");
        go.write(QString("%1 %2\n").arg(id).arg(GetCurrentProcessId()).toLatin1());
    }
    QImage image;
    auto old=[&] {
        require(GetForegroundWindow()==reinterpret_cast<HWND>(id),"fixture lost focus");
        qInfo()<<"pair"<<legacy.size();
        go.write("frame\n");
        require(go.waitForReadyRead(16000),"Go timeout");
        auto line=go.readLine().simplified().split(' ');
        if(line.size()!=3 || !line[0].toLongLong()) {
            go.closeWriteChannel();
            go.waitForFinished(1000);
            qWarning()<<line<<go.readAllStandardOutput().left(400);
        }
        require(line.size()==3 && line[0].toLongLong()>0,"Go fixture failed");
        legacy.append(line[0].toDouble()/1000);
        report["go_width"]=line[1].toInt();
        report["go_height"]=line[2].toInt();
    };
    auto current=[&] {
        QElapsedTimer timer;
        timer.start();
        QJsonObject phases;
        captureSeries(id,[&](QImage f,qint64 ms) {
            if(!phases.contains("first_ms")) phases["first_ms"]=ms;
            QPainter p(&f);
            p.fillRect(0,f.height()*3/4,f.width(),f.height(),Qt::black);
            p.end();
            auto key=QCryptographicHash::hash(QByteArrayView(reinterpret_cast<const char*>(f.constBits()),f.sizeInBytes()),
                                               QCryptographicHash::Sha256);
            require(!key.isEmpty(),"digest");
            if(compare || image.isNull()) {
                auto text=recognize(f).toLower();
                require(text.contains("timelens") && text.contains("时光机") &&
                    !text.contains("private") && !text.contains("9382"),"OCR/mask");
                QBuffer png;
                require(png.open(QIODevice::WriteOnly) && f.save(&png,"PNG"),"encode");
                image=std::move(f);
            }
        },compare?1:120,&phases);
        native.append(timer.nsecsElapsed()/1e6);
        sessions.append(phases);
    };
    int retries=0;
    for(int i=0;i<(compare?5:40);++i) {
        if(compare && i%2==0) old();
        try { current(); }
        catch(const std::runtime_error& e) {
            // Only this self-owned synthetic workload may restart a stalled session.
            if(compare || QByteArray(e.what())!="frame wait" || retries>=2) throw;
            ++retries;
            current();
        }
        if(compare && i%2) old();
        counters.append(resources());
    }
    if(compare) {
        go.closeWriteChannel();
        require(go.waitForFinished() && go.exitCode()==0 && image.width()==report["go_width"].toInt()
            && image.height()==report["go_height"].toInt(),"Go dimensions/exit");
        report["go_ms"]=legacy;
    } else {
        report["retries"]=retries;
        Sleep(5000);
        report["idle"]=resources();
        report["storage"]=storageBench(image);
    }
    report["width"]=image.width();
    report["height"]=image.height();
    report["native_ms"]=native;
    report["resources"]=counters;
    report["sessions"]=sessions;
    report["pass"]=true;
    return report;
}
