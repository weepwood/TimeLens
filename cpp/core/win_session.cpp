#include "win_session.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QSet>
#include <windows.h>
#include <appmodel.h>
#include <tlhelp32.h>
#include <dwmapi.h>
#include <wtsapi32.h>

namespace tl {
namespace {
struct Handle {
    HANDLE h;
    explicit Handle(HANDLE raw):h(raw){}
    Handle(const Handle&)=delete;
    ~Handle(){if(h && h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    explicit operator bool()const{return h && h!=INVALID_HANDLE_VALUE;}
};
QString pathOf(HANDLE h) {
    wchar_t path[32768];
    DWORD size=DWORD(std::size(path));
    if(!QueryFullProcessImageNameW(h,0,path,&size))return {};
    return QDir::fromNativeSeparators(QString::fromWCharArray(path,int(size)));
}
bool sameSession(DWORD pid) {
    DWORD ours=0,other=0;
    return ProcessIdToSessionId(GetCurrentProcessId(),&ours) &&
           ProcessIdToSessionId(pid,&other) && ours && ours==other;
}
bool eligible(HWND window,DWORD& pid,DWORD& tid) {
    if(!window || !IsWindowVisible(window) || IsIconic(window) ||
       GetAncestor(window,GA_ROOT)!=window || GetWindow(window,GW_OWNER)!=nullptr ||
       (GetWindowLongPtrW(window,GWL_EXSTYLE)&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE)))return false;
    tid=GetWindowThreadProcessId(window,&pid);
    if(!tid || !pid || pid==GetCurrentProcessId() || !sameSession(pid))return false;
    DWORD cloaked=0;
    return SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) && !cloaked;
}
bool blocksText(HWND focus) {
    wchar_t type[256]{};
    if(!GetClassNameW(focus,type,256))return true;
    auto name=QString::fromWCharArray(type).toLower();
    return name.contains("password") ||
        (name.contains("edit") && (GetWindowLongPtrW(focus,GWL_STYLE)&ES_PASSWORD));
}
Target checkWindow(HWND window,const privacy::Identity& app) {
    Target result;
    DWORD pid=0,tid=0;
    if(!eligible(window,pid,tid) || window!=GetForegroundWindow())return {};
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
    if(!process)return {};
    auto path=pathOf(process.h);
    if(path.compare(app.path,Qt::CaseInsensitive)!=0 || identify(path)!=app)return {};
    FILETIME created{},ended{},kernel{},user{};
    if(!GetProcessTimes(process.h,&created,&ended,&kernel,&user))return {};
    GUITHREADINFO gui{};
    gui.cbSize=sizeof(gui);
    DWORD focusPid=0;
    if(!GetGUIThreadInfo(tid,&gui) || gui.hwndActive!=window || !gui.hwndFocus ||
       (gui.flags & (GUI_INMENUMODE|GUI_INMOVESIZE|GUI_POPUPMENUMODE|GUI_SYSTEMMENUMODE)) ||
       GetAncestor(gui.hwndFocus,GA_ROOT)!=window ||
       !GetWindowThreadProcessId(gui.hwndFocus,&focusPid) || focusPid!=pid ||
       blocksText(gui.hwndFocus))return {};
    wchar_t title[2048]{};
    int length=GetWindowTextW(window,title,int(std::size(title)));
    if(length<=0 || length>=int(std::size(title))-1)return {};
    const auto text=QString::fromWCharArray(title,length);
    if(privacy::sensitive(text))return {};
    RECT rect{};
    if(!GetWindowRect(window,&rect) || rect.right<=rect.left || rect.bottom<=rect.top)return {};
    result.dpi=GetDpiForWindow(window);
    if(!result.dpi || GetForegroundWindow()!=window)return {};
    result.hwnd=quintptr(window);
    result.focus=quintptr(gui.hwndFocus);
    result.app=app;
    result.pid=pid;
    result.tid=tid;
    result.created=(quint64(created.dwHighDateTime)<<32)|created.dwLowDateTime;
    result.titleStamp=QCryptographicHash::hash(text.toUtf8(),QCryptographicHash::Sha256);
    result.bounds=QRect(rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top);
    return result;
}
}

privacy::Identity identify(const QString& input) {
    if(!privacy::valid({input,"local"}))return {};
    const auto fixed=[](const QString& p) {
        return GetDriveTypeW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(p.left(3)).utf16()))==DRIVE_FIXED;
    };
    if(!fixed(input))return {};
    QString path=QFileInfo(input).canonicalFilePath();
    if(!privacy::valid({path,"local"}) || !fixed(path))return {};
    Handle file(CreateFileW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()),
        GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!file)return {};
    BY_HANDLE_FILE_INFORMATION info{};
    char header[2]{};
    DWORD n{};
    if(!ReadFile(file.h,header,2,&n,nullptr) || n!=2 || header[0]!='M' || header[1]!='Z' ||
       !GetFileInformationByHandle(file.h,&info) ||
       (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return {};
    return {path,QString("%1-%2-%3-%4-%5").arg(info.dwVolumeSerialNumber)
        .arg(info.nFileIndexHigh).arg(info.nFileIndexLow)
        .arg(info.ftLastWriteTime.dwHighDateTime).arg(info.ftLastWriteTime.dwLowDateTime)};
}
QString executable(quint32 pid) {
    Handle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
    return p?pathOf(p.h):QString();
}
bool isOwnParent(quint32 pid,const QString& name) {
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    if(!snapshot || !sameSession(pid))return false;
    PROCESSENTRY32W p{};
    p.dwSize=sizeof(p);
    if(!Process32FirstW(snapshot.h,&p))return false;
    do {
        if(p.th32ProcessID==GetCurrentProcessId()) {
            auto actual=identify(executable(pid));
            auto expected=identify(QCoreApplication::applicationDirPath()+"/"+name);
            return p.th32ParentProcessID==pid && privacy::valid(actual) && actual==expected;
        }
    } while(Process32NextW(snapshot.h,&p));
    return false;
}
QString packageIdentity() {
    UINT32 length=0;
    if(GetCurrentPackageFullName(&length,nullptr)!=ERROR_INSUFFICIENT_BUFFER || !length || length>1024)return {};
    wchar_t fullName[1024]{};
    return GetCurrentPackageFullName(&length,fullName)==ERROR_SUCCESS ? QString::fromWCharArray(fullName):QString();
}
bool inputAllowed() {
    if(GetSystemMetrics(SM_REMOTESESSION))return false;
    DWORD id{};
    if(!ProcessIdToSessionId(GetCurrentProcessId(),&id) || !id ||
       id!=WTSGetActiveConsoleSessionId())return false;
    LPWSTR buffer=nullptr;
    DWORD bytes=0;
    if(!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,id,WTSSessionInfoEx,&buffer,&bytes))
        return false;
    const auto info=reinterpret_cast<const WTSINFOEXW*>(buffer);
    const bool ok=info && bytes>=sizeof(WTSINFOEXW) && info->Level==1 &&
        info->Data.WTSInfoExLevel1.SessionState==WTSActive &&
        info->Data.WTSInfoExLevel1.SessionFlags==WTS_SESSIONSTATE_UNLOCK;
    WTSFreeMemory(buffer);
    if(!ok)return false;
    HDESK desktop=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);
    if(!desktop)return false;
    wchar_t name[128]{};
    DWORD needed=0;
    bool normal=GetUserObjectInformationW(desktop,UOI_NAME,name,sizeof(name),&needed) &&
        !_wcsicmp(name,L"Default");
    CloseDesktop(desktop);
    return normal;
}
bool idle() {
    LASTINPUTINFO li{sizeof(LASTINPUTINFO)};
    return !GetLastInputInfo(&li) || DWORD(GetTickCount()-li.dwTime)>=5*60*1000;
}

QList<privacy::Identity> visibleApps() {
    QList<privacy::Identity> list;
    EnumWindows([](HWND w,LPARAM param)->BOOL {
        auto& apps=*reinterpret_cast<QList<privacy::Identity>*>(param);
        DWORD pid=0,tid=0;
        if(!eligible(w,pid,tid))return TRUE;
        auto path=executable(pid);
        if(path.isEmpty() || privacy::excluded(path))return TRUE;
        for(const auto& a:apps)if(a.path.compare(path,Qt::CaseInsensitive)==0)return TRUE;
        auto a=identify(path);
        if(privacy::valid(a) && !privacy::excluded(a.path))apps.append(a);
        return apps.size()<64;
    },reinterpret_cast<LPARAM>(&list));
    return list;
}
Target foreground(const QList<privacy::Rule>& rules,quintptr fixtureWindow,quint32 fixturePid) {
    auto hwnd=GetForegroundWindow();
    if(!hwnd || (fixtureWindow && quintptr(hwnd)!=fixtureWindow))return {};
    DWORD pid=0;
    if(!GetWindowThreadProcessId(hwnd,&pid) || !pid || (fixturePid && pid!=fixturePid))return {};
    // Do not query a title, a focus control or the pixels of an unapproved executable.
    auto path=executable(pid);
    if(path.isEmpty() || privacy::excluded(path))return {};
    for(const auto& r:rules) {
        if(r.mode==privacy::Denied || path.compare(r.app.path,Qt::CaseInsensitive))continue;
        auto found=checkWindow(hwnd,r.app);
        if(found && found.pid==pid)return found;
    }
    return {};
}
bool sameForeground(const Target& t) {
    return t && GetForegroundWindow()==reinterpret_cast<HWND>(t.hwnd) &&
        checkWindow(reinterpret_cast<HWND>(t.hwnd),t.app)==t;
}
}
