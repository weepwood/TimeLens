#include "recorder/session.h"
#include "core/protection.h"
#include "core/wire.h"
#include <QCoreApplication>
#include <QTimer>
#include <QLockFile>
#include <QScopeGuard>
#include <QThread>
#include <cstdio>
#include <roapi.h>
using namespace tl;

namespace {
bool reply(const QJsonObject& obj) {
    auto bytes=wire::pack(obj);
    DWORD written=0;
    return bytes.size()<=wire::ReplyLimit && WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),
            bytes.constData(),DWORD(bytes.size()),&written,nullptr) && written==bytes.size();
}
bool readAvailable(QByteArray& line) {
    HANDLE input=GetStdHandle(STD_INPUT_HANDLE);
    DWORD available=0;
    if(!PeekNamedPipe(input,nullptr,0,nullptr,&available,nullptr) || available>16384)return false;
    char buffer[2048];
    if(available) {
        DWORD n=0;
        if(!ReadFile(input,buffer,qMin<DWORD>(sizeof(buffer),available),&n,nullptr) || !n)return false;
        line.append(buffer,n);
    }
    return true;
}
}
int main(int argc,char** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    // Keep one MTA reference for the recorder lifetime. A capture and an OCR pass
    // may run sequentially on the last MTA thread in this otherwise headless app.
    if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))return 7;
    auto apartment=qScopeGuard([]{RoUninitialize();});
    QCoreApplication app(argc,argv);
    QCoreApplication::setApplicationName("TimeLens");
    if(GetFileType(GetStdHandle(STD_INPUT_HANDLE))!=FILE_TYPE_PIPE ||
       GetFileType(GetStdHandle(STD_OUTPUT_HANDLE))!=FILE_TYPE_PIPE)return 2;
    const QStringList args=app.arguments();
    const bool fixture=args.size()==6 && args[1]=="--fixture";
    const bool isolated=args.size()==5 && args[1]=="--sandbox" && args[3]=="--temporary";
    if(!fixture && !isolated && (args.size()!=3 || args[1]!="--local"))return 2;
    auto parts=args[2].split(',');
    if(parts.size()!=2 || !wire::token(parts[1]))return 2;
    quint32 pid=parts[0].toUInt();
    if(!isOwnParent(pid,fixture?"TimeLensSample.exe":"TimeLens.exe"))return 2;
    Owner owner;
    owner.process=OpenProcess(SYNCHRONIZE,FALSE,pid);
    auto name="Local\\TimeLens.Consent."+parts[1];
    owner.consent=OpenEventW(SYNCHRONIZE,FALSE,reinterpret_cast<LPCWSTR>(name.utf16()));
    auto close=qScopeGuard([&]{
        if(owner.process)CloseHandle(owner.process);
        if(owner.consent)CloseHandle(owner.consent);
    });
    if(!owner.alive() || !owner.consent)return 2;
    QString root=profilePath();
    if(fixture) {
        // Fixture mode cannot select another process or use the normal data directory.
        owner.fixturePid=pid;
        owner.fixtureWindow=quintptr(args[3].toULongLong());
        DWORD windowPid=0;
        if(!owner.fixtureWindow || !GetWindowThreadProcessId(reinterpret_cast<HWND>(owner.fixtureWindow),&windowPid)
            || windowPid!=pid || args[4]!="--temporary")return 2;
    }
    if(fixture || isolated) {
        root=QFileInfo(args.last()).canonicalFilePath();
        const auto tmp=QFileInfo(QDir::tempPath()).canonicalFilePath();
        if(tmp.isEmpty() || QFileInfo(root).absolutePath()!=tmp ||
           !QFileInfo(root).fileName().startsWith(fixture?"TimeLens-fixture-":"TimeLens-demo-"))return 2;

    }
    if(root.isEmpty() || !QDir().mkpath(root))return 3;
    QLockFile lock(root+"/recorder.lock");
    lock.setStaleLockTime(0);
    if(!lock.tryLock(0))return 4;
    try {
        Session session(root,owner);
        int last=0;
        auto started=GetTickCount64();
        QByteArray pending;
        if(!reply(session.state(0)))return 2;
        QTimer loop;
        QObject::connect(&loop,&QTimer::timeout,&app,[&]{
            try {
                if(!owner.alive() || !readAvailable(pending) ||
                   GetTickCount64()-started>wire::OwnerTimeout+2000) {
                    session.pause("disconnected");
                    return app.exit(0);
                }
                while(pending.contains('\n')) {
                    auto end=pending.indexOf('\n');
                    if(end<=0 || end>wire::RequestLimit)throw std::runtime_error("message length");
                    auto request=QJsonDocument::fromJson(pending.left(end)).object();
                    pending.remove(0,end+1);
                    if(!wire::valid(request,last) ||
                       (args[1]=="--sandbox" && request["cmd"]=="start"))
                        throw std::runtime_error("message order");
                    started=GetTickCount64();
                    last=request["id"].toInt();
                    session.handle(request);
                    started=GetTickCount64();
                    if(!reply(session.state(last)))throw std::runtime_error("pipe");
                    if(request["cmd"]=="quit")return app.quit();
                }
                if(pending.size()>wire::RequestLimit)throw std::runtime_error("partial line");
                session.tick();
            } catch(...) {
                session.pause("failed");
                app.exit(5);
            }
        });
        loop.start(50);
        int rc=app.exec();
        session.pause();
        // A driver call can hang past cancellation. No storage lives on that thread.
        auto end=GetTickCount64()+1200;
        while(session.pending() && GetTickCount64()<end) {
            session.tick();
            QThread::msleep(15);
        }
        if(session.pending())std::_Exit(rc);
        return rc;
    } catch(...) {
        reply({{"v",wire::Version},{"id",0},{"error","storage"}});
        return 6;
    }
}
