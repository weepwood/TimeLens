#include "session.h"
#include "core/protection.h"
#include "core/wire.h"
#include <QDateTime>
#include <QThread>

namespace tl {
static quint64 now(){return GetTickCount64();}
static qint64 utc(){return QDateTime::currentMSecsSinceEpoch();}
Session::Session(const QString& path,Owner who):owner(who),history(path,History::Access::Writer),
        config(path+"/policy.dpapi") {
    history.prune(utc());
    nextPurge=now()+600000;
    heartbeat=now();
}

void Session::clearFocus() {
    monitor.invalidate();
    current={};selected={};previous={};
    activityId=0; currentEpoch=0;
}
void Session::pause(QString why) {
    running=false;
    monitor.stop();
    clearFocus();
    approved.clear();
    digest.clear();
    reason=why;
}
bool Session::allowed()const{
    return running && !monitor.interrupted && owner.permits() &&
        now()-heartbeat<wire::OwnerTimeout && inputAllowed() &&
        (!owner.fixturePid ? !idle():true) && !digest.isEmpty() && fileDigest(config)==digest;
}
bool Session::permitted(quint64 epoch,privacy::Mode required)const{
    if(!current || !epoch || epoch!=monitor.generation->load() || epoch!=currentEpoch ||
       !allowed() || !sameForeground(current))return false;
    const auto mode=privacy::decide(approved,current.app,{true,true,true,false,epoch},currentEpoch);
    return mode>=required && monitor.generation->load()==epoch && owner.permits();
}

void Session::start(QByteArray expected) {
    if(running || task.valid())return pause("busy");
    if(!monitor.usable() || !inputAllowed() || !owner.permits())return pause("session");
    if(!history.writable())return pause("full");
    if(expected.isEmpty() || fileDigest(config)!=expected || !privacy::read(config,approved) ||
       fileDigest(config)!=expected)return pause("policy");
    int count=0;
    for(const auto& rule:approved) {
        if(rule.mode==privacy::Denied)continue;
        if(identify(rule.app.path)!=rule.app)return pause("identity");
        if(owner.fixturePid && rule.app!=identify(executable(owner.fixturePid)))return pause("identity");
        ++count;
    }
    if(!count)return pause("empty");
    if(!monitor.start())return pause("session");
    digest=expected;
    shots=dropped=0;
    nextPoll=lastPoll=now();
    running=true;
    reason="waiting";
}
void Session::handle(const QJsonObject& request) {
    heartbeat=now();
    auto cmd=request["cmd"].toString();
    if(cmd=="ping")return;
    lastChanged=0;
    if(cmd=="start")start(request["policy"].toString().toLatin1());
    else if(cmd=="pause" || cmd=="quit")pause();
    else if(cmd=="pin") {
        if(history.pin(request["row"].toInteger(),request["value"].toBool()))++revision;
    } else if(cmd=="remove" || cmd=="recent" || cmd=="clear") {
        // Erasure is always a barrier, including in-flight work.
        pause("erased");
        if(cmd=="remove")lastChanged=history.erase(request["row"].toInteger(),0);
        else lastChanged=history.erase(0,cmd=="recent"?utc()-900000:0);
        ++revision;
    }
}
void Session::settle() {
    if(!task.valid())return;
    if(task.wait_for(std::chrono::seconds(0))!=std::future_status::ready) {
        if(now()-taskAt>12000) {
            pause("timeout");
            // A stalled native call must never keep a background recorder alive.
            // There is no write transaction on the capture thread.
            std::_Exit(8);
        }
        return;
    }
    auto result=task.get();
    if(!running || currentEpoch!=taskEpoch || !permitted(taskEpoch,privacy::Snapshot))return;
    nextFrame=now()+(owner.fixturePid?550:5000);
    if(result.status!=Outcome::Ready) {
        ++dropped;
        switch(result.status) {
            case Outcome::Duplicate: reason="duplicate";break;
            case Outcome::Sensitive: reason="sensitive";break;
            case Outcome::NoText: reason="blank";break;
            case Outcome::OcrError: pause("ocr");break;
            case Outcome::CaptureError: reason="unavailable";break;
            case Outcome::SizeLimit: reason="limit";break;
            default: reason="waiting";break;
        }
        return;
    }
    if(!history.writable(result.frame.png.size()+result.frame.thumb.size()+result.frame.body.size()*6))
        return pause("full");
    const auto name=QFileInfo(current.app.path).fileName();
    auto id=history.snapshot(name,taskWall,result.frame,[&]{return permitted(taskEpoch,privacy::Snapshot);});
    if(id) {
        ++revision;
        ++shots;
        previous=std::move(result.frame.fingerprint);
        reason="saved";
    }
}
void Session::pollCapture(){
    if(selected.mode!=privacy::Snapshot || task.valid() || now()<nextFrame ||
       !permitted(currentEpoch,privacy::Snapshot))return;
    taskAt=now();
    taskWall=utc();
    taskEpoch=currentEpoch;
    Ticket ticket{current,selected,currentEpoch,monitor.generation,
         [who=owner,path=config,hash=digest]{
             return who.permits() && (who.fixturePid || !idle()) && fileDigest(path)==hash;
         }};
    reason="processing";
    task=std::async(std::launch::async,[ticket,prior=previous](){
        return grab(ticket,prior);
    });
}
void Session::observe() {
    const auto time=now();
    const auto stamp=utc();
    if(time-lastPoll>4500 || !inputAllowed() || monitor.interrupted)return pause("session");
    if(fileDigest(config)!=digest)return pause("policy");
    if(!owner.permits() || time-heartbeat>=wire::OwnerTimeout)return pause("disconnected");
    lastPoll=time;
    if(!owner.fixturePid && idle()) {
        if(current)clearFocus();
        reason="idle";
        return;
    }
    auto epoch=monitor.generation->load();
    auto target=foreground(approved,owner.fixtureWindow,owner.fixturePid);
    if(!target) {
        if(current)clearFocus();
        reason="waiting";
        return;
    }
    if(target!=current || epoch!=currentEpoch ||
       qAbs(stamp-wall-qint64(time-since))>2000 ||
       QDateTime::fromMSecsSinceEpoch(stamp).date()!=QDateTime::fromMSecsSinceEpoch(wall).date()) {
        clearFocus();
        current=target;
        currentEpoch=monitor.generation->load();
        for(auto& rule:approved)if(rule.app==target.app)selected=rule;
        since=time;
        wall=stamp;
        nextActivity=time+(owner.fixturePid?400:1000);
        nextFrame=time+(owner.fixturePid?550:1400);
        reason="settling";
        return;
    }
    if(time>=nextActivity) {
        if(!history.writable())return pause("full");
        auto id=history.activity(QFileInfo(current.app.path).fileName(),wall,wall+qint64(time-since),
            activityId,[&]{return permitted(currentEpoch,privacy::Activity);});
        if(!id){clearFocus();reason="waiting";return;}
        if(!activityId)reason="activity";
        activityId=id;
        nextActivity=time+3000;
        ++revision;
    }
    if(activityId)pollCapture();
}
void Session::tick() {
    if(running && (monitor.interrupted || !owner.permits() || now()-heartbeat>=wire::OwnerTimeout))
        pause(monitor.interrupted?"session":"disconnected");
    if(now()>=nextPurge) {
        if(history.prune(utc()))++revision;
        nextPurge=now()+600000;
    }
    if(running && now()>=nextPoll) {
        nextPoll=now()+240;
        observe();
    }
    settle();
}
QJsonObject Session::state(int id)const {
    return {{"v",wire::Version},{"id",id},{"running",running},{"reason",reason},{"busy",pending()},
        {"app",current?QFileInfo(current.app.path).fileName():QString()},
        {"shots",shots},{"dropped",dropped},{"revision",revision},{"affected",lastChanged},
        {"bytes",history.usedBytes()}};
}
}
