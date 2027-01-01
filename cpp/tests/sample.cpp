#include "desktop/window.h"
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
#include <winrt/Windows.Storage.h>
#include <QSaveFile>
#include <QScopeGuard>
#include <psapi.h>
#include <QJsonArray>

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
void verifyDesktop(Sheet& sheet,Channel& peer,const QString& dir,History& reader) {
    Desktop desktop(peer,dir,true,false);
    auto win=desktop.window;
    insist(win,"desktop loading");
    win->setFlags(Qt::Window|Qt::WindowDoesNotAcceptFocus|Qt::WindowTransparentForInput);
    win->resize(920,630);
    win->show();
    auto item=[&](const char* name){
        auto value=win->findChild<QObject*>(QString::fromLatin1(name));
        insist(value!=nullptr,name);
        return value;
    };
    auto click=[&](const char* name) {
        auto button=item(name);
        insist(button->property("enabled").toBool() && button->property("visible").toBool(),name);
        insist(QMetaObject::invokeMethod(button,"clicked"),name);
    };
    auto& view=desktop.view;
    auto& rules=desktop.rules;
    auto rows=[&](int size){return !view.loading() && view.rows().size()==size;};
    insist(until([&]{return win->isExposed() && rows(0);}),"desktop visible");
    insist(QMetaObject::invokeMethod(win,"navigate",Q_ARG(QVariant,QVariant(1))),"privacy navigation");
    insist(rules.items().size()==1 && rules.update(0,-1) && rules.addSample(),"desktop add card");
    insist(!rules.allowed() && !rules.prepare(),"desktop default denied");
    auto privacy=item("privacyView");
    insist(QMetaObject::invokeMethod(privacy,"setMode",Q_ARG(QVariant,QVariant(0)),
           Q_ARG(QVariant,QVariant(2))),"desktop enable dialog");
    click("presetButton");
    click("saveMaskButton");
    insist(rules.items()[0].toMap()["masks"].toList().size()==1 && rules.allowed()==1,"desktop saved mask");
    click("recordButton");
    insist(win->property("dialogOpen").toBool() && peer.state()=="paused","desktop waits for confirmation");
    // Changing the encrypted file, even to another valid policy, invalidates the pending approval.
    auto app=identify(QCoreApplication::applicationFilePath());
    insist(privacy::write(dir+"/policy.dpapi",{{app,privacy::Denied}}),"external change");
    click("confirmButton");
    insist(peer.state()=="paused" && reader.count()==0,"stale approval not consumed");
    rules.reload();
    insist(!rules.allowed(),"updated rules invalidated");
    insist(QMetaObject::invokeMethod(privacy,"setMode",Q_ARG(QVariant,QVariant(0)),
           Q_ARG(QVariant,QVariant(2))),"second dialog");
    click("presetButton");
    click("saveMaskButton");
    focus(sheet);
    click("recordButton");
    click("confirmButton");
    insist(until([&]{return peer.state()=="running" && peer.info()["remaining"].toInt()==60;}),"desktop started");
    insist(until([&]{return rows(2) && peer.info()["shots"].toInt()==1;},12000),"desktop frame");
    click("recordButton");
    insist(until([&]{return peer.state()=="paused" && !peer.busy();}),"desktop pause");
    auto history=item("historyView");
    insist(history->setProperty("query","时光机"),"desktop search");
    auto photo=item("selectedPhoto");
    insist(until([&]{return rows(1) && photo->property("status").toInt()==1;}),"desktop image decoded");
    auto row=view.rows().first().toMap();
    auto id=row["id"].toLongLong();
    insist(row["picture"].toBool() && row["app"]=="TimeLensSample.exe","desktop selected photo");
    insist(QMetaObject::invokeMethod(history,"toggleText"),"desktop inspect OCR");
    insist(until([&]{return view.body().contains("时光机");}) && !view.body().contains("PRIVATE",Qt::CaseInsensitive)
         && !view.body().contains(QString::number(sheet.shielded)),"desktop hidden text blocked");
    insist(QMetaObject::invokeMethod(history,"pin"),"desktop favorite");
    insist(until([&]{return rows(1) && view.rows()[0].toMap()["pinned"].toBool();}),"desktop favorite acknowledged");
    auto previous=view.epoch();
    click("deleteButton");
    insist(win->property("dialogOpen").toBool() && !reader.image(id,false).isEmpty(),"delete confirmation");
    click("confirmButton");
    insist(until([&]{return peer.state()=="paused" && rows(0) && view.body().isEmpty()
                   && reader.image(id,false).isEmpty();}) && view.epoch()>previous,"desktop delete and cache invalidation");
    insist(reader.list("时光机",false,false).isEmpty() && reader.image(id,true).isEmpty(),"desktop index erase");
    insist(!desktop.warnings,"clean QML integration");
    win->hide();
    qInfo()<<"PASS real QML consent, stale approval, mask, WGC, OCR, encrypted search, full image, pin and delete";
}
// A short resource trend from the dedicated child only. A focus change aborts
// the run. These counters are never part of the normal recording protocol.
int soak(Sheet& sheet,int cycles) {
    QTemporaryDir tmp(QDir::tempPath()+"/TimeLens-fixture-XXXXXX");
    insist(tmp.isValid(),"isolated soak directory");
    auto hwnd=HWND(sheet.winId());
    Channel peer(Channel::Mode::Fixture,tmp.path(),quintptr(hwnd));
    const auto path=tmp.filePath("policy.dpapi");
    auto identity=identify(QCoreApplication::applicationFilePath());
    insist(privacy::write(path,{{identity,privacy::Snapshot,{QRectF(0,.73,1,.27)}}}),"soak rules");
    focus(sheet);
    peer.reconnect();
    insist(until([&]{return peer.state()=="paused";},12000),"recorder startup");
    HANDLE process=OpenProcess(PROCESS_QUERY_INFORMATION,FALSE,DWORD(peer.fixtureRecorderPid()));
    insist(process!=nullptr,"resource counters");
    auto close=qScopeGuard([&]{CloseHandle(process);});
    QJsonArray samples;
    QElapsedTimer total;total.start();
    {
        History reader(tmp.path(),History::Access::ReadOnly);
        for(int cycle=0;cycle<cycles;++cycle) {
            insist(peer.begin(fileDigest(path)) && until([&]{return peer.state()=="running";}),"cycle start");
            for(int i=0;i<5;++i) {
                int n=cycle*5+i+1;
                sheet.number=(n%2?7429:8613);
                sheet.shielded=9300+n;
                sheet.repaint();
                QElapsedTimer timer;timer.start();
                insist(until([&]{return peer.snapshot()["shots"].toInt()>=i+1 ||
                    GetForegroundWindow()!=hwnd || peer.state()!="running";},13000),"capture timeout");
                insist(GetForegroundWindow()==hwnd && peer.state()=="running","foreground unavailable");
                auto saved=reader.list("",false,true);
                insist(saved.size()==qMin(n,History::PageSize+1) &&
                       reader.count()==n+cycle+1,"unexpected photo count");
                auto id=saved.first().toMap()["id"].toLongLong();
                for(bool thumb:{false,true}) {
                    auto img=QImage::fromData(reader.image(id,thumb));
                    insist(!img.isNull() && img.pixelColor(img.width()/2,img.height()*9/10)==Qt::black,"mask failed");
                }
                insist(!reader.text(id).contains("PRIVATE",Qt::CaseInsensitive) &&
                       !reader.text(id).contains(QString::number(sheet.shielded)),"hidden text");
                PROCESS_MEMORY_COUNTERS memory{sizeof(memory)};
                DWORD handles=0;
                insist(GetProcessMemoryInfo(process,&memory,sizeof(memory)) &&
                       GetProcessHandleCount(process,&handles),"counter read");
                samples.append(QJsonObject{{"n",n},{"observed_ms",timer.elapsed()},{"handles",int(handles)},
                    {"working_set",qint64(memory.WorkingSetSize)},{"peak",qint64(memory.PeakWorkingSetSize)}});
            }
            if(cycles>6) {
                sheet.shielded=1234;
                sheet.repaint();
                insist(until([&]{return peer.info()["reason"]=="duplicate";}),"masked dedup regression");
                sheet.secret=true;
                sheet.repaint();
                insist(until([&]{return peer.info()["reason"]=="sensitive";}),"sensitive frame");
                insist(peer.info()["shots"].toInt()==5 && reader.list("PASSWORD",false,true).isEmpty(),
                       "secret was saved");
                sheet.secret=false;
                sheet.repaint();
            }
            if(cycles>6 && cycle%2) {
                insist(privacy::write(path,{{identity,privacy::Denied}}),"withdraw");
                insist(until([&]{return peer.state()=="paused" && peer.info()["reason"]=="policy";}),"revocation");
                insist(privacy::write(path,{{identity,privacy::Snapshot,{QRectF(0,.73,1,.27)}}}),"restore isolated rules");
            } else peer.pause();
            insist(until([&]{return peer.state()=="paused" && !peer.busy();}),"soak pause");
            const auto count=reader.count();
            waitMs(270);
            insist(count==reader.count() && count==6*(cycle+1),"late write");
            if(cycles>6)qInfo()<<"verified cycle"<<cycle+1<<samples.last().toObject()["handles"].toInt();
        }
        peer.erase(0,"clear");
        insist(until([&]{return peer.state()=="paused" && reader.count()==0;}),"soak clear");
    }
    const auto elapsed=total.elapsed();
    peer.shutdown();
    insist(tmp.remove(),"soak cleanup");
    QJsonObject data{{"frames",samples},{"elapsed_ms",elapsed},{"cycles",cycles},{"dpi",int(GetDpiForWindow(hwnd))},
        {"fixture",true},{"qt",qVersion()},{"cleanup",true}};
    qInfo().noquote()<<QJsonDocument(data).toJson(QJsonDocument::Compact);
    if(cycles>6) {
        int first=samples.at(24).toObject()["handles"].toInt();
        int last=samples.last().toObject()["handles"].toInt();
        insist(last-first<40,"sustained handle drift");
    }
    return 0;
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
        insist(peer.snapshot()["packaged"].isBool() &&
           peer.snapshot()["packaged"].toBool()==!packageIdentity().isEmpty(),"worker package identity");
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
        auto safeCount=reader.count();
        sheet.setWindowTitle("Test PASSWORD");
        insist(until([&]{return reason()=="waiting";}),"sensitive title");
        waitMs(750);
        insist(reader.count()==safeCount && shotCount()==2,"no write under sensitive title");
        auto hwnd=HWND(sheet.winId());
        auto secretInput=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_PASSWORD,40,32,100,24,
                                        hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
        insist(secretInput!=nullptr,"synthetic protected field");
        SetFocus(secretInput);
        sheet.setWindowTitle("TimeLens Sample");
        waitMs(1300);
        insist(GetFocus()==secretInput && reason()=="waiting" && reader.count()==safeCount,"native protected field");
        DestroyWindow(secretInput);
        SetFocus(hwnd);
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
        verifyDesktop(sheet,peer,dir,reader);
    }
    peer.shutdown();
    insist(tmp.remove(),"cleanup");
    qInfo()<<"PASS fixture consent, activity, masked WGC/OCR, dedup, search, revoke, pause, crash, erase";
    return 0;
}
}
int main(int argc,char** argv) {
    QApplication app(argc,argv);
    // Only the separate test package can opt into verification without a CLI argument.
    const bool packagedTest=packageIdentity().startsWith("TimeLens.RecorderCheck_");
    const bool extended=app.arguments().contains("--endurance") && !packagedTest;
    const bool repeat=(app.arguments().contains("--soak") && !packagedTest) || extended;
    const bool test=app.arguments().contains("--verify") || packagedTest || repeat;
    Sheet sheet(test);
    sheet.show();
    if(test) {
        app.setQuitOnLastWindowClosed(false);
        QTimer::singleShot(400,&app,[&]{
            int code=2;
            QString step="unexpected";
            try {code=repeat?soak(sheet,extended?60:6):verify(sheet);step="done";}
            catch(const std::exception& e){qCritical()<<"Failed:"<<e.what();step=e.what();code=1;}
            catch(...){qCritical()<<"Fixture exception";}
            if(packagedTest)try {
                auto folder=winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path();
                QDir base(QString::fromWCharArray(folder.c_str()));
                QSaveFile file(base.filePath("TimeLensRecorderCheck.json"));
                auto report=QJsonDocument(QJsonObject{{"qt",qVersion()},{"packaged",true},
                    {"passed",code==0},{"step",step}}).toJson();
                if(!file.open(QIODevice::WriteOnly) || file.write(report)!=report.size() || !file.commit())code=4;
            } catch(...) {code=5;}
            app.exit(code);
        });
    }
    return app.exec();
}
