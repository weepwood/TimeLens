#pragma once
#include "../desktop/policy.h"
#include <QRect>

namespace tl {
struct Target {
    privacy::Identity app;
    quintptr hwnd=0, focus=0;
    quint32 pid=0, tid=0;
    quint64 created=0;
    QRect bounds;
    quint32 dpi=0;
    QByteArray titleStamp; // Volatile only. Never sent to the UI or saved.
    bool operator==(const Target&) const = default;
    explicit operator bool() const {return hwnd!=0;}
};
privacy::Identity identify(const QString& path);
QString executable(quint32 pid);
QString packageIdentity();
bool inputAllowed();
bool idle();
QList<privacy::Identity> visibleApps();
Target foreground(const QList<privacy::Rule>& approved,quintptr fixtureWindow=0,quint32 fixturePid=0);
bool sameForeground(const Target& target);
bool isOwnParent(quint32 pid,const QString& name);
}
