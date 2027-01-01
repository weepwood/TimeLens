#include "channel.h"
#include "wire.h"
#include <QCoreApplication>
#include <QRandomGenerator>
#include <QScopeGuard>

namespace tl {
Channel::Channel(Mode m,QString dir,quintptr hwnd):mode(m),root(dir),fixture(hwnd) {
    clock.start();
    worker.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a){a->flags|=CREATE_NO_WINDOW;});
    connect(&worker,&QProcess::readyReadStandardOutput,this,&Channel::receive);
    connect(&worker,&QProcess::readyReadStandardError,this,[this]{worker.readAllStandardError();});
    connect(&worker,&QProcess::finished,this,[this]{
        if(!closing && phase!="offline")fail("connection");
    });
    connect(&worker,&QProcess::errorOccurred,this,[this]{
        if(!closing && phase!="offline")fail("connection");
    });
    connect(&beat,&QTimer::timeout,this,[this]{
        if(!queued.isEmpty()) {
            auto limit=phase=="erasing" || phase=="connecting" ? wire::MaintenanceTimeout:wire::OwnerTimeout;
            if(clock.elapsed()-queued.head().time>limit)fail("timeout");
            return;
        }
        if(phase=="running" || phase=="paused")write("ping");
    });
    beat.setInterval(mode==Mode::Fixture?180:wire::Heartbeat);
}
Channel::~Channel(){shutdown();}
void Channel::shutdown() {
    if(closing)return;
    closing=true;
    beat.stop();
    if(consent)ResetEvent(consent);
    if(worker.state()!=QProcess::NotRunning) {
        worker.closeWriteChannel();
        if(!worker.waitForFinished(2300)){worker.kill();worker.waitForFinished(1200);}
    }
    drop();
}
void Channel::drop(){
    if(consent){ResetEvent(consent);CloseHandle(consent);consent=nullptr;}
    beat.stop();
    queued.clear();
    bytes.clear();
}
void Channel::fail(QString reason) {
    if(closing)return;
    phase="offline";
    drop();
    if(worker.state()!=QProcess::NotRunning) worker.kill();
    last={{"reason",reason}};
    emit changed();
    emit transportFailure();
}
void Channel::reconnect() {
    if(closing || worker.state()!=QProcess::NotRunning || phase!="offline")return;
    drop();
    if(worker.isOpen())worker.readAllStandardOutput();
    serial=barrier=0;
    QString token;
    for(int n=0;n<8;++n)token+=QString("%1").arg(QRandomGenerator::system()->generate(),8,16,QChar('0'));
    auto name="Local\\TimeLens.Consent."+token;
    consent=CreateEventW(nullptr,TRUE,FALSE,reinterpret_cast<LPCWSTR>(name.utf16()));
    if(!consent || GetLastError()==ERROR_ALREADY_EXISTS)return fail("connection");
    QStringList arguments{mode==Mode::Local?"--local":mode==Mode::Fixture?"--fixture":"--sandbox",
        QString::number(QCoreApplication::applicationPid())+","+token};
    if(mode==Mode::Fixture)arguments<<QString::number(fixture);
    if(mode!=Mode::Local)arguments<<"--temporary"<<root;
    phase="connecting";
    last={};
    queued.enqueue({0,"hello",clock.elapsed()});
    beat.start();
    worker.start(QCoreApplication::applicationDirPath()+"/TimeLens.Recorder.exe",arguments);
    emit changed();
}

bool Channel::write(QString name,QJsonObject fields) {
    if(closing || worker.state()!=QProcess::Running || queued.size()>=8 || serial>=2000000000){
        fail("connection");
        return false;
    }
    fields["cmd"]=name;
    fields["v"]=wire::Version;
    fields["id"]=++serial;
    const auto data=wire::pack(fields);
    if(!wire::valid(fields,serial-1) || data.size()>wire::RequestLimit || worker.write(data)!=data.size()){
        fail("connection");
        return false;
    }
    queued.enqueue({serial,name,clock.elapsed()});
    return true;
}
bool Channel::begin(const QByteArray& hash,int minutes) {
    if(!wire::validMinutes(minutes) || mode==Mode::Sandbox || phase!="paused" || busy() || !wire::token(QString::fromLatin1(hash)))return false;
    if(!consent || !SetEvent(consent)){fail("connection");return false;}
    if(!write("start",{{"policy",QString::fromLatin1(hash)},{"minutes",minutes}}))return false;
    barrier=serial;
    phase="starting";
    emit changed();
    return true;
}
void Channel::pause() {
    if(consent)ResetEvent(consent);
    if(phase!="running" && phase!="starting")return;
    if(!write("pause"))return;
    barrier=serial;
    phase="stopping";
    emit changed();
}
void Channel::pin(qint64 id,bool value) {
    if(id>0 && (phase=="paused" || phase=="running"))write("pin",{{"row",id},{"value",value}});
}
void Channel::erase(qint64 id,QString scope) {
    if(phase!="paused" || busy())return;
    if(scope=="remove" && id>0) {
        if(!write("remove",{{"row",id}}))return;
    } else if(scope=="recent" || scope=="clear") {
        if(!write(scope))return;
    } else return;
    phase="erasing";
    barrier=serial;
    emit changed();
}
void Channel::receive() {
    if(closing || phase=="offline")return;
    bytes+=worker.readAllStandardOutput();
    if(bytes.size()>wire::ReplyLimit*10)return fail("connection");
    while(bytes.contains('\n')) {
        auto n=bytes.indexOf('\n');
        if(queued.isEmpty() || n<=0 || n>wire::ReplyLimit)return fail("connection");
        auto message=QJsonDocument::fromJson(bytes.left(n)).object();
        bytes.remove(0,n+1);
        auto item=queued.dequeue();
        switch(wire::classify(message,item.id,barrier)) {
            case wire::Response::Reject: return fail("connection");
            case wire::Response::StorageError: return fail("storage");
            case wire::Response::Stale: continue;
            case wire::Response::Accept: break;
        }
        message.remove("id");
        const bool active=message["running"].toBool();
        if(active && (item.operation=="hello" || item.operation=="pause" ||
           !consent || WaitForSingleObject(consent,0)!=WAIT_OBJECT_0))return fail("connection");
        if(!active && consent)ResetEvent(consent);
        if(!active && message["reason"]=="resources")return fail("resources");
        const bool refresh=last["revision"]!=message["revision"] || item.operation=="hello" ||
                          (phase!="paused" && !active);
        const QString next=active?"running":"paused";
        bool notify=phase!=next || last!=message;
        last=message;
        phase=next;
        if(notify)emit changed();
        if(refresh)emit refreshed();
        if(item.operation=="clear" || item.operation=="remove" || item.operation=="recent")
            emit erased(message["affected"].toInt());
    }
    if(bytes.size()>wire::ReplyLimit)fail("connection");
}
void Channel::killForTest(){if(mode!=Mode::Local)worker.kill();}
void Channel::heartbeatForTest(bool enabled) {
    if(mode!=Mode::Fixture)return;
    if(enabled)beat.start();else beat.stop();
}
void Channel::invalidateForTest() {
    if(mode==Mode::Fixture)worker.write("{\"v\":2,\"cmd\":\"start\",\"id\":0}\n");
}
void Channel::interruptForTest() {
    if(mode==Mode::Fixture)worker.closeWriteChannel();
}
}
