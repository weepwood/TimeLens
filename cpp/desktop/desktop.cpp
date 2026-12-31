#include "rules.h"
#include "shell.h"
#include "library.h"
#include "core/protection.h"
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QLockFile>
#include <QTemporaryDir>
#include <QMessageBox>
#include <QScopeGuard>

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
    VERIFY(action(win,"begin"));
    VERIFY(until([&]{return rows(2);}));
    VERIFY(action(win,"move"));
    VERIFY(until([&]{return !view.body().isEmpty();}));
    VERIFY(view.body().contains("山野"));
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
    VERIFY(rules.prepare() && !rules.activate() && peer.state()=="paused");
    VERIFY(rules.update(0,-1) && !rules.allowed());
    VERIFY(action(win,"settings"));
    VERIFY(action(win,"return"));
    VERIFY(until([&]{return rows(7);}));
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
    const bool preview=args.contains("--preview");
    const bool demo=args.contains("--demo");
    const bool isolated=test || preview || demo;
    const bool examples=test || demo || (preview && args.contains("--history"));
    std::unique_ptr<QTemporaryDir> sandbox;
    if(isolated) {
        sandbox=std::make_unique<QTemporaryDir>(QDir::tempPath()+"/TimeLens-demo-XXXXXX");
        if(!sandbox->isValid())return 7;
        if(examples && !seedExamples(*sandbox))return 8;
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
    Rules rules(root+"/policy.dpapi",peer,isolated);
    Library view(root);
    Shell platform(peer,isolated,examples && !test);
    QObject::connect(&peer,&tl::Channel::changed,&view,[&]{
        if(peer.state()=="offline" || peer.state()=="erasing")view.connected(false);
        else if(peer.state()=="paused" || peer.state()=="running")view.connected(true);
    });
    QObject::connect(&peer,&tl::Channel::refreshed,&view,&Library::refresh);
    QQmlApplicationEngine engine;
    bool warnings=false;
    QObject::connect(&engine,&QQmlEngine::warnings,&app,[&]{warnings=true;});
    engine.addImageProvider("history",view.provider());
    engine.rootContext()->setContextProperty("control",&peer);
    engine.rootContext()->setContextProperty("platformUi",&platform);
    engine.rootContext()->setContextProperty("policy",&rules);
    engine.rootContext()->setContextProperty("library",&view);
    engine.load(QUrl("qrc:/desktop/Home.qml"));
    if(engine.rootObjects().isEmpty())return 2;
    auto win=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if(!win)return 2;
    if(args.contains("--compact"))win->resize(920,630);
    if(args.contains("--wide"))win->resize(1440,900);
    platform.attach(win);
    auto done=qScopeGuard([&]{platform.detach();peer.shutdown();});
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&peer,&tl::Channel::pause);
    win->show();
    QTimer::singleShot(0,&peer,&tl::Channel::reconnect);
    if(test || preview)QTimer::singleShot(100,&app,[&]{
        if(test) {
            const bool result=desktopTest(win,peer,rules,view);
            app.exit(!result?10:warnings?11:0);
            return;
        }
        if(!until([&]{return peer.state()=="paused" && !view.loading() &&
                    (!examples || view.rows().size()==7);}))return app.exit(12);
        for(auto mode:QStringList{"privacy","mask","settings","confirm","text","search","enlarge","favorite","activity"})
            if(args.contains("--"+mode) && !action(win,"preview-"+mode))return app.exit(13);
        QTimer::singleShot(900,&app,[&]{
            auto path=QCoreApplication::applicationDirPath()+"/preview.png";
            auto image=win->grabWindow();
            app.exit(!image.save(path)?14:warnings?11:0);
        });
    });
    return app.exec();
}
