#include "window.h"
#include "core/protection.h"
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QLockFile>
#include <QTemporaryDir>
#include <QMessageBox>
#include <QScopeGuard>
#include <QDateTime>

bool seedExamples(const QTemporaryDir& sandbox);

namespace {
bool until(const std::function<bool()>& check,int timeout=9000) {
    QElapsedTimer clock;
    clock.start();
    while(clock.elapsed()<timeout) {
        QCoreApplication::processEvents(QEventLoop::AllEvents,20);
        if(check())return true;
        QThread::msleep(15);
    }
    return check();
}
bool action(QObject* window,QString name) {
    QVariant ok;
    return QMetaObject::invokeMethod(window,"exercise",Q_RETURN_ARG(QVariant,ok),
               Q_ARG(QVariant,QVariant(name))) && ok.toBool();
}
bool desktopTest(QQuickWindow* win,tl::Channel& peer,Rules& rules,Library& view) {
#define VERIFY(condition) do {if(!(condition)){qCritical()<<"desktop check failed"<<__LINE__;return false;}}while(false)
    auto rows=[&](int n){return !view.loading() && view.rows().size()==n;};
    VERIFY(until([&]{return peer.state()=="paused" && rows(7);}));
    VERIFY(action(win,"day") && until([&]{return rows(7) && view.hours().size()==24;}));
    VERIFY(view.hours().at(9).toInt()==2 && view.hours().at(13).toInt()==1);
    VERIFY(action(win,"hour") && until([&]{return rows(2);}));
    VERIFY(action(win,"playPair") && until([&]{return action(win,"playedPair");},4000));
    VERIFY(action(win,"allApps") && until([&]{return rows(7) && view.hours().isEmpty();}));
    VERIFY(action(win,"apps") && until([&]{return view.applications().size()==4;}));
    VERIFY(action(win,"oneApp") && until([&]{return rows(2);}));
    VERIFY(action(win,"allApps") && until([&]{return rows(7);}));
    VERIFY(action(win,"wideQuery") && until([&]{return rows(2);}));
    VERIFY(action(win,"move") && until([&]{return view.hits().size()==1;}));
    VERIFY(action(win,"begin"));
    VERIFY(until([&]{return rows(2);}));
    VERIFY(action(win,"move"));
    VERIFY(until([&]{return !view.body().isEmpty();}));
    VERIFY(view.body().contains("山野") && view.hits().size()==1);
    VERIFY(until([&]{return action(win,"hit");}));
    VERIFY(action(win,"photo") && view.body().isEmpty() && view.hits().isEmpty());
    VERIFY(until([&]{return action(win,"zoom");}));
    VERIFY(action(win,"shrink"));
    VERIFY(action(win,"star"));
    VERIFY(until([&]{return rows(3);}));
    VERIFY(action(win,"miss"));
    VERIFY(until([&]{return rows(0);}));
    VERIFY(action(win,"rules"));
    VERIFY(rules.items().size()==1 && rules.items()[0].toMap()["mode"].toInt()==0);
    VERIFY(rules.update(0,1));
    VERIFY(rules.update(0,2));
    VERIFY(action(win,"mask"));
    rules.reload();
    VERIFY(rules.items()[0].toMap()["masks"].toList().size()==1);
    VERIFY(rules.prepare() && !rules.activate(15) && peer.state()=="paused");
    VERIFY(rules.update(0,-1) && !rules.allowed());
    VERIFY(action(win,"settings"));
    VERIFY(action(win,"return"));
    VERIFY(until([&]{return rows(7);}));
    VERIFY(action(win,"day") && until([&]{return view.hours().size()==24;}));
    VERIFY(action(win,"begin") && until([&]{return rows(2) && view.hours().size()==24;}));
    VERIFY(action(win,"move") && until([&]{return !view.hits().isEmpty();}));
    VERIFY(action(win,"conceal") && rows(0) && view.body().isEmpty() && view.hits().isEmpty()
           && view.hours().isEmpty() && view.applications().isEmpty());
    VERIFY(action(win,"reveal"));
    VERIFY(until([&]{return rows(7) && peer.state()=="paused";}));
    peer.killForTest();
    VERIFY(until([&]{return peer.state()=="offline" && rows(0);}));
    VERIFY(until([&]{peer.reconnect();return peer.state()=="paused" && rows(7);}));
    peer.erase(0,"clear");
    VERIFY(until([&]{return peer.state()=="paused" && rows(0) && view.body().isEmpty();}));
    VERIFY(action(win,"empty"));
    qInfo()<<"PASS desktop history, text, filters, pin, masks, sandbox isolation, reconnect, erase";
    return true;
#undef VERIFY
}

bool seedPages(const QTemporaryDir& temp) {
    try {
        tl::History db(temp.path(),tl::History::Access::Writer);
        const auto now=QDateTime::currentMSecsSinceEpoch();
        for(int i=0;i<105;++i){
            auto stamp=now-(105-i)*10000;
            if(!db.activity("Code.exe",stamp,stamp+5000,0,[]{return true;}))return false;
        }
        return true;
    } catch(...){return false;}
}
bool testPages(QQuickWindow* win,Library& library) {
    auto timeline=win->findChild<QObject*>("historyView");
    if(!timeline)return false;
    auto selected=[&](int page,int id){
        return until([&]{return !library.loading() && library.page()==page &&
            timeline->property("selectedId").toLongLong()==id;});
    };
    return selected(1,105) &&
        action(win,"olderBoundary") && selected(2,57) &&
        action(win,"olderBoundary") && selected(3,9) &&
        action(win,"newerBoundary") && selected(2,10) &&
        action(win,"resumeBoundary") && selected(1,58) && action(win,"resumed") &&
        action(win,"halt") && action(win,"conceal") && library.rows().isEmpty();
}

bool seedRules(const QTemporaryDir& sandbox,bool test) {
    QList<privacy::Rule> rules;
    const auto binary=QCoreApplication::applicationFilePath();
    for(auto name:QStringList{"TimeLensSample.exe","Code.exe","Notes.exe"}) {
        auto dest=sandbox.filePath(name);
        if(!QFile::copy(binary,dest))return false;
        auto app=tl::identify(dest);
        if(!privacy::valid(app))return false;
        if(test) {rules.append({app,privacy::Denied});break;}
        if(rules.isEmpty())rules.append({app,privacy::Snapshot,{QRectF(0,.73,1,.27)}});
        else rules.append({app,rules.size()==1?privacy::Activity:privacy::Denied});
    }
    return privacy::write(sandbox.filePath("policy.dpapi"),rules);
}
}

int main(int argc,char** argv) {
    QApplication app(argc,argv);
    QCoreApplication::setApplicationName("TimeLens");
    app.setFont(QFont("Microsoft YaHei UI"));
    const auto args=app.arguments();
    const bool test=args.contains("--self-test");
    const bool pages=test && args.contains("--pages");
    const bool preview=args.contains("--preview");
    const bool demo=args.contains("--demo");
    const bool isolated=test || preview || demo;
    const bool examples=test || demo || (preview && args.contains("--history"));
    std::unique_ptr<QTemporaryDir> sandbox;
    if(isolated) {
        sandbox=std::make_unique<QTemporaryDir>(QDir::tempPath()+"/TimeLens-demo-XXXXXX");
        if(!sandbox->isValid())return 7;
        if(examples && !(pages?seedPages(*sandbox):seedExamples(*sandbox)))return 8;
        if((test || (preview && (args.contains("--privacy") || args.contains("--mask") ||
           args.contains("--confirm")))) && !seedRules(*sandbox,test))return 9;
    }
    auto root=isolated?sandbox->path():tl::profilePath();
    if(root.isEmpty() || !QDir().mkpath(root)) {
        if(!isolated)QMessageBox::warning(nullptr,"TimeLens","无法创建本地目录，已安全退出。");
        return 3;
    }
    QLockFile lock(root+"/desktop.lock");
    lock.setStaleLockTime(0);
    if(!lock.tryLock()) {
        if(!isolated)QMessageBox::information(nullptr,"TimeLens","无法独占本地目录。若已运行，请从系统托盘打开 TimeLens。");
        return 4;
    }
    tl::Channel peer(isolated?tl::Channel::Mode::Sandbox:tl::Channel::Mode::Local,root);
    Desktop desktop(peer,root,isolated,examples && !test);
    auto* win=desktop.window;
    auto& rules=desktop.rules;
    auto& view=desktop.view;
    auto& warnings=desktop.warnings;
    if(!win)return 2;
    if(args.contains("--compact"))win->resize(920,630);
    if(args.contains("--wide"))win->resize(1440,900);
    auto done=qScopeGuard([&]{peer.shutdown();});
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&peer,&tl::Channel::pause);
    win->show();
    QTimer::singleShot(0,&peer,&tl::Channel::reconnect);
    if(test || preview)QTimer::singleShot(100,&app,[&]{
        if(test) {
            const bool result=pages?testPages(win,view):desktopTest(win,peer,rules,view);
            app.exit(!result?10:warnings?11:0);
            return;
        }
        if(!until([&]{return peer.state()=="paused" && !view.loading() &&
                    (!examples || view.rows().size()==7);}))return app.exit(12);
        for(auto mode:QStringList{"privacy","mask","settings","confirm","search","day","hour","favorite","activity","text","enlarge","zoom","curtain"}) {
            if(!args.contains("--"+mode))continue;
            if(QString(mode)=="zoom"){
                if(!until([&]{return action(win,"preview-zoom");}))return app.exit(13);
            } else if(!action(win,"preview-"+mode))return app.exit(13);
            if((QString(mode)=="search" || QString(mode)=="day" || QString(mode)=="hour") && !until([&]{return !view.loading();}))return app.exit(13);
        }
        QTimer::singleShot(900,&app,[&]{
            auto path=QCoreApplication::applicationDirPath()+"/preview.png";
            auto image=win->grabWindow();
            app.exit(!image.save(path)?14:warnings?11:0);
        });
    });
    return app.exec();
}
