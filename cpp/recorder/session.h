#pragma once
#include "core/history.h"
#include "core/capture_thread.h"
#include "monitor.h"
#include "timing.h"
#include <future>
namespace tl {
struct Owner {
    HANDLE process=nullptr;
    HANDLE consent=nullptr;
    quint32 fixturePid=0;
    quintptr fixtureWindow=0;
    bool alive()const {return WaitForSingleObject(process,0)==WAIT_TIMEOUT;}
    bool permits()const {return alive() && WaitForSingleObject(consent,0)==WAIT_OBJECT_0;}
};

class Session {
    Owner owner;
    Monitor monitor;
    History history;
    QString config;
    QByteArray digest;
    QList<privacy::Rule> approved;
    bool running=false;
    QString reason="paused";
    quint64 heartbeat=0,lastPoll=0,nextPoll=0,nextPurge=0;
    int revision=0,shots=0,dropped=0,lastChanged=0;
    Target current;
    quint64 currentEpoch=0;
    qint64 activityId=0;
    Schedule visit;
    Limit limit;
    privacy::Rule selected;
    CaptureThread capture;
    std::future<Result> task;
    quint64 taskEpoch=0,taskAt=0;
    qint64 taskWall=0;
    Fingerprint previous;
    void clearFocus();
    void start(QByteArray expected,int minutes);
    void settle();
    void observe();
    void pollCapture();
    bool allowed()const;
    bool permitted(quint64 epoch,privacy::Mode required) const;
public:
    Session(const QString& path,Owner owner);
    void pause(QString why="paused");
    void handle(const QJsonObject& command);
    void tick();
    QJsonObject state(int request)const;
    bool pending()const{return task.valid();}
};
}
