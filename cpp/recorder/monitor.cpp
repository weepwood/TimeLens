#include <QtGlobal>
#include "monitor.h"
#include <wtsapi32.h>
namespace tl {
thread_local Monitor* Monitor::current=nullptr;

LRESULT CALLBACK Monitor::windowProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    if(current && (msg==WM_WTSSESSION_CHANGE || msg==WM_QUERYENDSESSION ||
      (msg==WM_POWERBROADCAST && (w==PBT_APMSUSPEND || w==PBT_APMRESUMEAUTOMATIC ||
                                  w==PBT_APMRESUMESUSPEND)))) {
        current->interrupted=true;
        current->invalidate();
    }
    return DefWindowProcW(hwnd,msg,w,l);
}
void CALLBACK Monitor::focusProc(HWINEVENTHOOK,DWORD,HWND,LONG,LONG,DWORD,DWORD) {
    // Even an A -> B -> A switch between two timer ticks invalidates the old frame.
    if(current)current->invalidate();
}
Monitor::Monitor(){
    current=this;
    WNDCLASSW c{};
    c.hInstance=GetModuleHandleW(nullptr);
    c.lpszClassName=L"TimeLens.Local.ConsentSink";
    c.lpfnWndProc=windowProc;
    if(!RegisterClassW(&c))return;
    sink=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,c.lpszClassName,L"",WS_POPUP,
                         0,0,0,0,nullptr,nullptr,c.hInstance,nullptr);
    if(sink)registered=WTSRegisterSessionNotification(sink,NOTIFY_FOR_THIS_SESSION);
}
Monitor::~Monitor(){
    stop();
    if(registered)WTSUnRegisterSessionNotification(sink);
    if(sink)DestroyWindow(sink);
    current=nullptr;
}
bool Monitor::start(){
    if(!usable() || hook)return false;
    interrupted=false;
    hook=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,nullptr,focusProc,
                         0,0,WINEVENT_OUTOFCONTEXT);
    invalidate();
    return hook!=nullptr;
}
void Monitor::stop(){
    if(hook)UnhookWinEvent(hook);
    hook=nullptr;
    invalidate();
}
}
