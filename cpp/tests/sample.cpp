#include "core/channel.h"
#include "core/history.h"
#include "core/protection.h"
#include <QApplication>
#include <QPainter>
#include <QWidget>
#include <QWindow>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <QDebug>
#include <QTimer>
#include <QThread>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QDateTime>
#include <cstdio>
#include <windows.h>

using namespace tl;
namespace {
class Sheet final: public QWidget {
public:
    int number=7429;
    int shielded=9382;
    bool secret=false;
    explicit Sheet(bool test) {
        setWindowFlags(Qt::Window|Qt::FramelessWindowHint|(test?Qt::WindowStaysOnTopHint:Qt::WindowFlags{}));
        setWindowTitle("TimeLens Sample");
        resize(720,420);
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);
        p.fillRect(rect(),Qt::white);
        p.fillRect(0,0,width(),58,QColor("#29284c"));
        p.setPen(Qt::white);
        p.setFont(QFont("Microsoft YaHei UI",12));
        p.drawText(28,37,"TimeLens    /    测试卡     ·     点击切换画面，Esc 关闭");
        p.drawText(width()-42,37,"×");
        p.setPen(QColor("#1a2341"));
        p.setFont(QFont("Arial",36,QFont::Bold));
        p.drawText(38,143,"TIMELENS "+QString::number(number));
        p.setFont(QFont("Microsoft YaHei",31));
        p.drawText(38,222,secret?"PASSWORD 9876":"个人电脑时光机");
        p.setFont(QFont("Microsoft YaHei UI",13));
        p.drawText(40,273,"建议遮住下方色块，验证隐私区域");
        p.fillRect(0,315,width(),105,QColor("#ffc89a"));
        p.setFont(QFont("Arial",30,QFont::Bold));
        p.drawText(40,383,"PRIVATE "+QString::number(shielded));
    }
    void mousePressEvent(QMouseEvent* e) override {
        if(e->position().y()<57 && e->position().x()>width()-62){close();return;}
        if(e->position().y()<57 && windowHandle()){windowHandle()->startSystemMove();return;}
        number=number==7429?8613:7429;
        update();
    }
    void keyPressEvent(QKeyEvent* e)override{
        if(e->key()==Qt::Key_Escape)close();
        if(e->key()==Qt::Key_Space){number=number==7429?8613:7429;update();}
    }
};
void insist(bool ok,const char* stage) {
    if(!ok)throw std::runtime_error(stage);
}
bool until(const std::function<bool()>& f,int ms=8000) {
    QElapsedTimer timer;timer.start();
    while(timer.elapsed()<ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents,25);
        if(f())return true;
        QThread::msleep(15);
    }
    return f();
}
void waitMs(int ms){until([]{return false;},ms);}
void focus(QWidget& sheet) {
    sheet.showNormal();sheet.raise();sheet.activateWindow();
    auto hwnd=reinterpret_cast<HWND>(sheet.winId());
    ShowWindow(hwnd,SW_SHOWNORMAL);
    SetForegroundWindow(hwnd);
    if(!until([&]{return GetForegroundWindow()==hwnd;},7500)) {
        qWarning()<<"fixture focus unavailable"<<IsWindowVisible(hwnd)<<IsIconic(hwnd)<<inputAllowed();
        throw std::runtime_error("fixture focus");
    }
}
int verify(Sheet& sheet) {
    QTemporaryDir tmp(QDir::tempPath()+"/TimeLens-fixture-XXXXXX");
    insist(tmp.isValid(),"isolated folder");
    auto dir=tmp.path();
    Channel peer(Channel::Mode::Fixture,dir,quintptr(sheet.winId()));
    auto path=dir+"/policy.dpapi";
    const auto identity=identify(QCoreApplication::applicationFilePath());
    auto reason=[&]{return peer.snapshot()["reason"].toString();};
    auto shotCount=[&]{return peer.snapshot()["shots"].toInt();};
    QString previous;
    QObject::connect(&peer,&Channel::changed,&sheet,[&]{
        auto phase=peer.state()+"/"+reason();
        if(previous!=phase) {
            qInfo().noquote()<<phase;
            previous=phase;
        }
    });
    auto connectWorker=[&]{
        peer.reconnect();
        insist(until([&]{return peer.state()=="paused";},12000),"paused on connect");
        insist(!peer.busy(),"idle connect");
    };
    auto stop=[&]{
        peer.pause();
        insist(until([&]{return peer.state()=="paused" && !peer.busy();}),"pause fence");
    };
    auto select=[&](privacy::Mode mode){
        insist(privacy::write(path,{{identity,mode,{QRectF(0,.73,1,.27)}}}),"policy save");
        insist(peer.begin(fileDigest(path)),"send start");
        insist(until([&]{return peer.state()=="running" || peer.state()=="paused";}),"start response");
    };
    focus(sheet);
    insist(inputAllowed(),"interactive Windows session");
    connectWorker();
    {
        History reader(dir,History::Access::ReadOnly);
        insist(reader.count()==0,"fresh profile");
        select(privacy::Denied);
        insist(peer.state()=="paused" && reason()=="empty","deny by default");
        insist(peer.begin(QByteArray(64,'a')),"send stale policy");
        insist(until([&]{return peer.state()=="paused" && reason()=="policy";}),"reject stale policy");
        select(privacy::Activity);
        insist(until([&]{return reader.count()>0;}),"activity");
        waitMs(800);
        stop();
        insist(reader.count()==1 && reader.list("",false,true).isEmpty(),"no screenshot for activity");
        select(privacy::Snapshot);
        insist(peer.state()=="running","snapshot consent");
        insist(until([&]{return shotCount()==1 || peer.state()=="offline";},14000) && shotCount()==1,"WGC OCR insert");
        auto rows=reader.list("时光机",false,true);
        insist(rows.size()==1 && !reader.list("TIMELENS",false,true).isEmpty(),"bilingual search");
        const auto first=rows.first().toMap()["id"].toLongLong();
        insist(!reader.text(first).contains("9382") && !reader.text(first).contains("PRIVATE",Qt::CaseInsensitive),
            "no hidden OCR");
        for(bool thumbnail:{false,true}) {
            auto image=QImage::fromData(reader.image(first,thumbnail));
            insist(!image.isNull() && image.pixelColor(image.width()/4,image.height()*9/10)==Qt::black &&
                image.pixelColor(image.width()/4,image.height()*6/10)!=Qt::black,"stored redaction");
        }
        sheet.shielded=9123;sheet.repaint();
        insist(until([&]{return reason()=="duplicate";}),"masked dedup");
        insist(shotCount()==1,"dedup count");
        sheet.secret=true;sheet.repaint();
        insist(until([&]{return reason()=="sensitive";}),"sensitive rejection");
        insist(reader.list("PASSWORD",false,false).isEmpty() && shotCount()==1,"no sensitive write");
        sheet.secret=false;sheet.number=8613;sheet.repaint();
        insist(until([&]{return shotCount()==2;},12000),"changed frame");
        Sheet unapproved(true);
        unapproved.setWindowTitle("TimeLens Other");
        focus(unapproved);
        insist(until([&]{return reason()=="waiting";}),"switch barrier");
        auto count=reader.count();
        waitMs(1200);
        insist(reader.count()==count,"no write on foreign focus");
        unapproved.hide();
        focus(sheet);
        insist(until([&]{return reason()=="settling";}),"focus restored");
        insist(privacy::write(path,{{identity,privacy::Denied}}),"revoke");
        insist(until([&]{return peer.state()=="paused" && reason()=="policy";}),"stop on external revoke");
        waitMs(850);
        insist(reader.count()==count,"revocation barrier");
        select(privacy::Snapshot);
        insist(until([&]{return reason()=="processing" && peer.busy();}),"pending frame");
        peer.pause();
        auto pendingCount=reader.count();
        stop();
        waitMs(900);
        insist(reader.count()==pendingCount && reader.list("",false,true).size()==2,"reject pending frame");
        peer.pin(first,true);
        insist(until([&]{return reader.list("",true,true).size()==1;}),"pin");
        peer.killForTest();
        insist(until([&]{return peer.state()=="offline";}),"worker crash");
        waitMs(450);
        connectWorker();
        insist(reader.list("",true,true).size()==1,"preserve after crash");
        peer.erase(first,"remove");
        insist(until([&]{return peer.state()=="paused" && reader.image(first,false).isEmpty();}),"erase frame");
        peer.erase(0,"recent");
        insist(until([&]{return peer.state()=="paused" && reader.count()==0;}),"erase recent");
        select(privacy::Activity);
        insist(peer.state()=="running","consent after reconnect");
        peer.invalidateForTest();
        insist(until([&]{return peer.state()=="offline";}),"bad protocol disconnect");
        waitMs(450);
        connectWorker();
        peer.interruptForTest();
        insist(until([&]{return peer.state()=="offline";}),"broken pipe");
        waitMs(300);
        connectWorker();
        insist(reader.count()==0,"no resurrected results");
        select(privacy::Activity);
        peer.heartbeatForTest(false);
        insist(until([&]{return peer.state()=="offline";},11000),"lost heartbeat");
        auto before=reader.count();
        waitMs(500);
        connectWorker();
        insist(reader.count()==before,"manual restart remains paused");
        peer.erase(0,"clear");
        insist(until([&]{return peer.state()=="paused" && reader.count()==0;}),"clear after reconnect");
    }
    peer.shutdown();
    insist(tmp.remove(),"cleanup");
    qInfo()<<"PASS fixture consent, activity, masked WGC/OCR, dedup, search, revoke, pause, crash, erase";
    return 0;
}
}
int main(int argc,char** argv) {
    QApplication app(argc,argv);
    const bool test=app.arguments().contains("--verify");
    Sheet sheet(test);
    sheet.show();
    if(test) {
        app.setQuitOnLastWindowClosed(false);
        QTimer::singleShot(400,&app,[&]{
            try {app.exit(verify(sheet));}
            catch(const std::exception& e){qCritical()<<"Failed:"<<e.what();app.exit(1);}
            catch(...){qCritical()<<"Fixture exception";app.exit(2);}
        });
    }
    return app.exec();
}
