#include "recorder/session.h"
#include "core/protection.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QScopeGuard>
#include <QDebug>
#include <wtsapi32.h>

using namespace tl;
#define CHECK(value) do {if(!(value)){qCritical()<<"session gate failed"<<__LINE__;return 1;}}while(false)
namespace {
// Obtain the private sink created by Monitor on this test's own thread only.
HWND ownSink() {
    HWND result=nullptr;
    EnumThreadWindows(GetCurrentThreadId(),[](HWND hwnd,LPARAM out)->BOOL {
        wchar_t name[128]{};
        GetClassNameW(hwnd,name,128);
        if(wcscmp(name,L"TimeLens.Local.ConsentSink"))return TRUE;
        *reinterpret_cast<HWND*>(out)=hwnd;
        return FALSE;
    },reinterpret_cast<LPARAM>(&result));
    return result;
}
}
int main(int argc,char**argv) {
    QCoreApplication application(argc,argv);
    QTemporaryDir dir;
    CHECK(dir.isValid() && inputAllowed());
    Owner owner;
    owner.fixturePid=GetCurrentProcessId();
    owner.fixtureWindow=quintptr(CreateWindowExW(WS_EX_NOACTIVATE,L"STATIC",L"hidden",
        WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr));
    owner.process=GetCurrentProcess();
    owner.consent=CreateEventW(nullptr,TRUE,TRUE,nullptr);
    auto done=qScopeGuard([&]{DestroyWindow(HWND(owner.fixtureWindow));CloseHandle(owner.consent);});
    CHECK(owner.fixtureWindow && owner.permits());
    auto rule=identify(QCoreApplication::applicationFilePath());
    const auto path=dir.filePath("policy.dpapi");
    CHECK(privacy::write(path,{{rule,privacy::Activity}}));
    Session session(dir.path(),owner);
    History reader(dir.path(),History::Access::ReadOnly);
    auto sink=ownSink();
    CHECK(sink && GetWindowThreadProcessId(sink,nullptr)==GetCurrentThreadId());
    auto go=[&]{
        session.handle({{"cmd","start"},{"policy",QString::fromLatin1(fileDigest(path))},{"minutes",15}});
        session.tick();
        return session.state(1)["running"].toBool();
    };
    // Inject notifications only into this test's invisible local sink. No machine lock,
    // sleep, settings changes, external processes or real screen acquisition.
    for(int i=0;i<12;++i) {
        for(auto event:{WTS_SESSION_LOCK,WTS_SESSION_UNLOCK,WTS_SESSION_LOGOFF,
                        WTS_CONSOLE_DISCONNECT,WTS_REMOTE_CONNECT,WTS_CONSOLE_CONNECT}) {
            CHECK(go());
            SendMessageW(sink,WM_WTSSESSION_CHANGE,event,0);
            session.tick();
            CHECK(!session.state(1)["running"].toBool() && session.state(1)["reason"]=="session");
            SendMessageW(sink,WM_WTSSESSION_CHANGE,WTS_SESSION_UNLOCK,0);
            session.tick();
            CHECK(!session.state(2)["running"].toBool() && !session.pending());
        }
        for(auto event:{PBT_APMSUSPEND,PBT_APMRESUMEAUTOMATIC,PBT_APMRESUMESUSPEND}) {
            CHECK(go());
            SendMessageW(sink,WM_POWERBROADCAST,event,0);
            session.tick();
            CHECK(!session.state(3)["running"].toBool() && session.state(3)["reason"]=="session");
        }
        CHECK(go());
        ResetEvent(owner.consent);
        session.tick();
        CHECK(!session.state(4)["running"].toBool() && !go());
        SetEvent(owner.consent);
        CHECK(!session.state(5)["running"].toBool());
    }
    CHECK(!session.pending() && !reader.count());
    qInfo()<<"PASS 108 native session/power notifications, 12 consent withdrawals, no automatic restart or history";
    return 0;
}
