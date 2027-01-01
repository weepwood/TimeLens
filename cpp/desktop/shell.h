#pragma once
#include "core/channel.h"
#include "core/win_session.h"
#include <QApplication>
#include <QAbstractNativeEventFilter>
#include <QQuickWindow>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QPainter>
#include <wtsapi32.h>

class Shell final : public QObject,public QAbstractNativeEventFilter {
    Q_OBJECT
    Q_PROPERTY(QString shortcut READ shortcut CONSTANT)
    Q_PROPERTY(bool trayReady READ trayReady CONSTANT)
    Q_PROPERTY(bool demo READ demo CONSTANT)
    tl::Channel& channel;
    const bool sandbox,examples,available;
    bool subscribed=false;
    QString hotkey;
    QMenu menu;
    QSystemTrayIcon tray;
    QQuickWindow* window=nullptr;
    QIcon logo(bool active=false)const {
        QPixmap icon(64,64);
        icon.fill(Qt::transparent);
        QPainter p(&icon);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(active?QColor("#CC3D54"):QColor("#564BD6"));
        p.drawRoundedRect(0,0,64,64,17,17);
        p.setPen(QPen(Qt::white,5,Qt::SolidLine,Qt::RoundCap));
        p.drawEllipse(12,12,40,40);
        if(active) {
            p.setBrush(Qt::white);p.drawEllipse(27,27,10,10);
        } else {
            p.drawLine(32,20,32,33);p.drawLine(32,33,42,38);
        }
        p.end();
        return QIcon(icon);
    }
public:
    Shell(tl::Channel& peer,bool isolated,bool sample)
      :channel(peer),sandbox(isolated),examples(sample),
       available(!sandbox && QSystemTrayIcon::isSystemTrayAvailable()) {
        if(sandbox)return;
        if(RegisterHotKey(nullptr,77,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'P'))
            hotkey="Ctrl + Alt + P";
        else if(RegisterHotKey(nullptr,77,MOD_CONTROL|MOD_ALT|MOD_SHIFT|MOD_NOREPEAT,'P'))
            hotkey="Ctrl + Alt + Shift + P";
        qApp->installNativeEventFilter(this);
    }
    QString shortcut()const{return hotkey;}
    bool trayReady()const{return available;}
    bool demo()const{return examples;}
    void attach(QQuickWindow* win) {
        window=win;
        win->setIcon(logo());
        if(sandbox)return;
        subscribed=WTSRegisterSessionNotification(HWND(win->winId()),NOTIFY_FOR_THIS_SESSION);
        if(!available)return;
        auto show=[this]{
            if(!window || !tl::inputAllowed())return;
            if(window->visibility()==QWindow::Minimized)window->showNormal();else window->show();
            window->raise();window->requestActivate();
        };
        menu.addAction("打开 TimeLens",this,show);
        auto stop=menu.addAction("立即暂停",this,&Shell::stopNow);
        menu.addAction("暂停并遮住历史",this,&Shell::conceal);
        menu.addSeparator();
        menu.addAction("退出 TimeLens",this,[this]{stopNow();qApp->quit();});
        tray.setContextMenu(&menu);
        connect(&tray,&QSystemTrayIcon::activated,this,[show](auto reason){
            if(reason==QSystemTrayIcon::Trigger || reason==QSystemTrayIcon::DoubleClick)show();
        });
        auto update=[this,stop]{
            bool active=channel.state()=="running" || channel.state()=="starting";
            stop->setEnabled(active);
            tray.setIcon(logo(active));
            tray.setToolTip(active?"TimeLens · 正在记录授权应用\n点击打开，右键暂停":
                channel.state()=="offline"?"TimeLens · 进程已断开":"TimeLens · 未记录");
        };
        connect(&channel,&tl::Channel::changed,this,update);
        update();
        tray.show();
        qApp->setQuitOnLastWindowClosed(false);
    }
    void detach() {
        tray.hide();
        if(subscribed && window)WTSUnRegisterSessionNotification(HWND(window->winId()));
        subscribed=false;
        window=nullptr;
    }
    ~Shell()override {
        if(!sandbox)qApp->removeNativeEventFilter(this);
        if(!hotkey.isEmpty())UnregisterHotKey(nullptr,77);
    }
    bool nativeEventFilter(const QByteArray&,void* msg,qintptr*)override {
        auto m=static_cast<MSG*>(msg);
        if(m->message==WM_HOTKEY && m->wParam==77){stopNow();return true;}
        if(m->message==WM_QUERYENDSESSION || m->message==WM_WTSSESSION_CHANGE ||
           (m->message==WM_POWERBROADCAST && (m->wParam==PBT_APMSUSPEND ||
              m->wParam==PBT_APMRESUMEAUTOMATIC || m->wParam==PBT_APMRESUMESUSPEND))) {
            conceal();
            if(window && available)window->hide();
        }
        return false;
    }
    Q_INVOKABLE bool launchExample() {
        if(sandbox)return false;
        channel.pause();
        return QProcess::startDetached(QCoreApplication::applicationFilePath(),{"--demo"});
    }
    Q_INVOKABLE bool openCard() {
        if(sandbox)return false;
        return QProcess::startDetached(QCoreApplication::applicationDirPath()+"/TimeLensSample.exe",QStringList{});
    }
    Q_INVOKABLE bool canReveal()const{return sandbox || tl::inputAllowed();}
    Q_INVOKABLE void conceal(){channel.pause();emit privacyRequested();}
    Q_INVOKABLE void stopNow(){channel.pause();emit stopRequested();}
signals:
    void stopRequested();
    void privacyRequested();
};
