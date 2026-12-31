#pragma once
#include <QtGlobal>
#include <windows.h>
#include <atomic>
#include <memory>
namespace tl {
// The hook lives only for an active consent session. No per-window history here.
class Monitor {
    static thread_local Monitor* current;
    HWINEVENTHOOK hook=nullptr;
    HWND sink=nullptr;
    bool registered=false;
    static LRESULT CALLBACK windowProc(HWND,UINT,WPARAM,LPARAM);
    static void CALLBACK focusProc(HWINEVENTHOOK,DWORD,HWND,LONG,LONG,DWORD,DWORD);
public:
    std::shared_ptr<std::atomic<quint64>> generation=std::make_shared<std::atomic<quint64>>(1);
    bool interrupted=false;
    Monitor();
    ~Monitor();
    bool start();
    void stop();
    void invalidate(){generation->fetch_add(1);}
    bool usable()const{return sink && registered;}
};
}
