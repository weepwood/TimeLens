#include "probe.h"
#include <QQuickImageProvider>
#include <QQuickWindow>
#include <QQmlApplicationEngine>
#include <QTimer>
#include <QBuffer>
#include <QPainter>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QGuiApplication>
#include <atomic>
#include <QThread>
#include <cstdio>

class Tiles final: public QQuickImageProvider {
    QList<QByteArray> png;
public:
    std::atomic<int> decoded{0}, started{0};
    const int delay = qBound(0,qEnvironmentVariableIntValue("TIMELENS_TILE_DELAY_MS"),30);
    Tiles():QQuickImageProvider(Image) {
        for(int i=0;i<256;++i) {
            QImage image(240,136,QImage::Format_RGB32);
            image.fill(QColor::fromHsv(i,155,120));
            QPainter p(&image);
            p.fillRect(0,0,240,24,Qt::white);
            p.drawText(12,17,QString("TimeLens / %1").arg(i));
            p.setPen(Qt::white);
            for(int k=0;k<7;++k) p.drawLine(15,34+k*14,70+(k*19+i)%145,34+k*14);
            p.end();
            QBuffer out;
            out.open(QIODevice::WriteOnly);
            require(image.save(&out,"PNG"),"thumbnail PNG");
            png.append(out.data());
        }
    }
    QImage requestImage(const QString& id,QSize* size,const QSize&) override {
        ++started;
        if(delay) QThread::msleep(delay);
        auto image=QImage::fromData(png.at(id.toInt()%256),"PNG");
        if(size) *size=image.size();
        if(!image.isNull()) ++decoded;
        return image;
    }
};

int timelineTest(QGuiApplication& app) {
    QQmlApplicationEngine engine;
    auto tiles=new Tiles;
    engine.addImageProvider("tiles",tiles);
    engine.load(QUrl("qrc:/Scroll.qml"));
    if(engine.rootObjects().isEmpty()) return 2;
    auto win=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if(!win) return 2;
    QList<double> intervals;
    QElapsedTimer clock;
    int frames=0, stalled=0;
    bool scheduled=false;
    clock.start();
    auto report=[&](bool complete) {
        std::sort(intervals.begin(),intervals.end());
        int last=win->property("last").toInt();
        bool pass=complete && tiles->decoded>200 && last>90000 && !win->property("errors").toInt();
        QJsonObject r{{"frames",int(intervals.size())},{"decoded",tiles->decoded.load()},
            {"started",tiles->started.load()},{"delay_ms",tiles->delay},{"last",last},
            {"stalled_swaps",stalled},{"pass",pass}};
        for(auto name:{"requested","ready","superseded","errors"}) r[name]=win->property(name).toInt();
        if(complete) {
            r["p50_ms"]=intervals[299];
            r["p95_ms"]=intervals[569];
            r["max_ms"]=intervals.last();
        }
        std::puts(QJsonDocument(r).toJson(QJsonDocument::Compact).constData());
        app.exit(pass?0:1);
    };
    QObject::connect(win,&QQuickWindow::frameSwapped,&app,[&]{
        // Asynchronous image completions also emit frameSwapped. Advance only
        // when all four full tiles are ready for this viewport.
        if(scheduled) return;
        QVariant ready;
        if(!QMetaObject::invokeMethod(win,"visibleReady",Q_RETURN_ARG(QVariant,ready)) || !ready.toBool()) {
            ++stalled;
            win->update();
            return;
        }
        if(++frames>30) intervals.append(clock.nsecsElapsed()/1e6);
        clock.restart();
        if(frames==630) return report(true);
        scheduled=true;
        QTimer::singleShot(0,win,[&]{
            win->setProperty("step",frames);
            scheduled=false;
        });
    },Qt::QueuedConnection);
    QTimer::singleShot(45000,&app,[&]{report(false);});
    return app.exec();
}
