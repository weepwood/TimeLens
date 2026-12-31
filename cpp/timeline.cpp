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
#include <cstdio>

class Tiles final: public QQuickImageProvider {
    QList<QByteArray> png;
public:
    std::atomic<int> decoded{0};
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
    int frames=0;
    QObject::connect(win,&QQuickWindow::frameSwapped,&app,[&]{
        if(++frames>30) intervals.append(clock.nsecsElapsed()/1e6);
        clock.start();
        if(frames==630) {
            std::sort(intervals.begin(),intervals.end());
            bool pass=tiles->decoded>200 && win->property("last").toInt()>90000;
            QJsonObject r{{"frames",600},{"p50_ms",intervals[299]},{"p95_ms",intervals[569]},
                {"max_ms",intervals.last()},{"decoded",tiles->decoded.load()},{"pass",pass}};
            std::puts(QJsonDocument(r).toJson(QJsonDocument::Compact).constData());
            app.exit(pass?0:1);
        } else win->setProperty("step",frames);
    },Qt::QueuedConnection);
    QTimer::singleShot(45000,&app,[&]{app.exit(3);});
    return app.exec();
}
