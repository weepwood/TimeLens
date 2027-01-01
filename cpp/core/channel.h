#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QJsonObject>
#include <QQueue>
#include <QElapsedTimer>
#include <windows.h>

namespace tl {
// The UI and the isolated test client share the same transport and state machine.
class Channel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QVariantMap info READ info NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
public:
    enum class Mode { Local, Sandbox, Fixture };
    explicit Channel(Mode mode,QString root={},quintptr fixture=0);
    ~Channel() override;
    QString state()const{return phase;}
    QVariantMap info()const{return last.toVariantMap();}
    bool busy()const{return last["busy"].toBool();}
    const QJsonObject& snapshot()const{return last;}
    bool begin(const QByteArray& policyHash,int minutes=60);
    Q_INVOKABLE void pause();
    Q_INVOKABLE void reconnect();
    Q_INVOKABLE void pin(qint64 id,bool value);
    Q_INVOKABLE void erase(qint64 id,QString scope);
    void shutdown();
    qint64 fixtureRecorderPid()const{return mode==Mode::Fixture ? worker.processId():0;}
    void killForTest();
    void heartbeatForTest(bool enabled);
    void invalidateForTest();
    void interruptForTest();
signals:
    void changed();
    void refreshed();
    void erased(int count);
    void transportFailure();
private:
    struct Request {int id; QString operation; qint64 time;};
    Mode mode;
    QString root;
    quintptr fixture;
    HANDLE consent=nullptr;
    QProcess worker;
    QElapsedTimer clock;
    QTimer beat;
    QQueue<Request> queued;
    QString phase="offline";
    QJsonObject last;
    QByteArray bytes;
    int serial=0;
    int barrier=0;
    bool closing=false;
    bool write(QString name,QJsonObject fields={});
    void receive();
    void fail(QString reason);
    void drop();
};
}
