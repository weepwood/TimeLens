#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QProcess>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QPainter>
#include <QTimer>
#include <QAbstractNativeEventFilter>
#include <windows.h>
#include "rules.h"

class Control final: public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString shortcut READ shortcut CONSTANT)
    QProcess child;
    QTimer timeout;
    QString status="connecting";
    QString hotkey;
    QByteArray expected;
    void set(QString next) {
        if(status==next) return;
        status=next;
        emit changed();
    }
    void fail() {
        timeout.stop();
        expected.clear();
        child.kill();
        set("offline");
    }
    void send(bool test) {
        if(child.state()!=QProcess::Running) return fail();
        expected=test?"1 TESTING":"1 PAUSED";
        set("waiting");
        timeout.start(3000);
        if(child.write(test?"1 TEST\n":"1 PAUSE\n")<0) fail();
    }
public:
    explicit Control(bool test) {
        if(!test) {
            if(RegisterHotKey(nullptr,77,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'P')) hotkey="Ctrl  +  Alt  +  P";
            else if(RegisterHotKey(nullptr,77,MOD_CONTROL|MOD_ALT|MOD_SHIFT|MOD_NOREPEAT,'P'))
                hotkey="Ctrl  +  Alt  +  Shift  +  P";
        }
        qApp->installNativeEventFilter(this);
        timeout.setSingleShot(true);
        connect(&timeout,&QTimer::timeout,this,&Control::fail);
        connect(&child,&QProcess::finished,this,[this]{timeout.stop(); set("offline");});
        connect(&child,&QProcess::errorOccurred,this,[this]{timeout.stop(); set("offline");});
        connect(&child,&QProcess::readyReadStandardOutput,this,[this]{
            if(child.bytesAvailable()>128) return fail();
            while(child.canReadLine()) {
                const auto message=child.readLine().trimmed();
                if(message=="1 TESTING" && expected=="1 PAUSED") continue;
                if(message!=expected || expected.isEmpty()) return fail();
                expected.clear();
                timeout.stop();
                set(message=="1 PAUSED"?"paused":"testing");
            }
        });
    }
    ~Control() override {
        qApp->removeNativeEventFilter(this);
        if(!hotkey.isEmpty()) UnregisterHotKey(nullptr,77);
        disconnect(&child,nullptr,this,nullptr);
        if(child.state()!=QProcess::NotRunning) {
            child.closeWriteChannel();
            if(!child.waitForFinished(1000)) {child.kill(); child.waitForFinished(1000);}
        }
    }
    bool nativeEventFilter(const QByteArray&,void* msg,qintptr*) override {
        auto m=static_cast<MSG*>(msg);
        if(m->message==WM_HOTKEY && m->wParam==77) {pause();return true;}
        return false;
    }
    QString shortcut() const {return hotkey;}
    QString state() const {return status;}
    void crashTest(){child.kill();}
    Q_INVOKABLE void reconnect() {
        if(child.state()!=QProcess::NotRunning) return;
        set("connecting");
        expected="1 PAUSED";
        timeout.start(5000);
        child.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a){a->flags|=CREATE_NO_WINDOW;});
        child.start(QCoreApplication::applicationDirPath()+"/TimeLens.Recorder.exe",QStringList{});
    }
    Q_INVOKABLE void exercise(){if(status=="paused")send(true);}
    Q_INVOKABLE void pause(){
        if(status=="testing" || (status=="waiting" && expected=="1 TESTING")) send(false);
    }
signals:
    void changed();
};

int main(int argc,char** argv) {
    QApplication app(argc,argv);
    app.setFont(QFont("Microsoft YaHei UI"));
    bool test=app.arguments().contains("--self-test");
    const bool preview=app.arguments().contains("--preview");
    QTemporaryDir sandbox;
    if((test||preview) && !sandbox.isValid())return 7;
    auto path=test||preview?sandbox.filePath("rules.json"):
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/QtPreview/rules.json";
    if(test || (preview && app.arguments().contains("--privacy"))) {
        auto fixture=identify(QCoreApplication::applicationFilePath());
        if(!privacy::valid(fixture) || !privacy::write(path,{{fixture,privacy::Denied}})) return 9;
    }
    Rules policy(path);
    Control control(test);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("control",&control);
    engine.rootContext()->setContextProperty("policy",&policy);
    engine.load(QUrl("qrc:/desktop/Home.qml"));
    if(engine.rootObjects().isEmpty()) return 2;
    auto win=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if(!win)return 2;
    if(app.arguments().contains("--compact")) win->resize(920,630);
    if(preview && app.arguments().contains("--privacy")) win->setProperty("page",1);
    if(preview && app.arguments().contains("--mask")) QMetaObject::invokeMethod(win,"previewMask");
    if(test) {
        QVariant passed;
        if(!QMetaObject::invokeMethod(win,"exerciseUi",Q_RETURN_ARG(QVariant,passed)) || !passed.toBool())return 8;
    }
    if(preview && app.arguments().contains("--settings")) win->setProperty("page",2);
    QPixmap logo(64,64);
    logo.fill(Qt::transparent);
    QPainter p(&logo);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen); p.setBrush(QColor("#564bd6")); p.drawRoundedRect(0,0,64,64,16,16);
    p.setPen(QPen(Qt::white,5)); p.drawEllipse(12,12,40,40); p.drawLine(32,18,32,33); p.drawLine(32,33,44,38); p.end();
    win->setIcon(QIcon(logo));
    QMenu menu;
    QSystemTrayIcon tray{QIcon(logo)};
    auto show=[&]{win->showNormal();win->raise();win->requestActivate();};
    menu.addAction("打开 TimeLens",show);
    menu.addAction("暂停演练",&control,&Control::pause);
    menu.addSeparator();
    menu.addAction("退出",&app,&QCoreApplication::quit);
    tray.setContextMenu(&menu);
    QObject::connect(&tray,&QSystemTrayIcon::activated,&app,[&](auto reason){
        if(reason==QSystemTrayIcon::Trigger || reason==QSystemTrayIcon::DoubleClick) show();
    });
    QObject::connect(&control,&Control::changed,&app,[&]{
        tray.setToolTip("TimeLens · "+(control.state()=="testing"?QString("演练中"):QString("未记录"))+" · 无屏幕采集");
    });
    int step=0;
    if(test) {
        QTimer::singleShot(15000,&app,[&]{app.exit(5);});
        QObject::connect(&control,&Control::changed,&app,[&]{
            auto state=control.state();
            if(state=="connecting" || state=="waiting")return;
            const QStringList expected{"paused","testing","paused","testing","offline","paused"};
            if(step>=expected.size() || state!=expected[step++]) {app.exit(4);return;}
            QTimer::singleShot(50,&app,[&]{
                switch(step) {
                    case 1: case 3: control.exercise();break;
                    case 2: control.pause();break;
                    case 4: control.crashTest();break;
                    case 5: control.reconnect();break;
                    case 6: app.exit(0);break;
                }
            });
        });
    } else {
        const bool hasTray=QSystemTrayIcon::isSystemTrayAvailable();
        win->setProperty("hasTray",hasTray);
        if(hasTray) {tray.show(); app.setQuitOnLastWindowClosed(false);}
        win->show();
        if(preview) {
            QTimer::singleShot(900,&app,[&]{
                const auto path=QCoreApplication::applicationDirPath()+"/preview.png";
                app.exit(win->grabWindow().save(path)?0:6);
            });
        }
    }
    QTimer::singleShot(0,&control,&Control::reconnect);
    return app.exec();
}
#include "desktop.moc"
