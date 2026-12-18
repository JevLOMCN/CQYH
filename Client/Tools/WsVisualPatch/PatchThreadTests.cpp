#define WIN32_LEAN_AND_MEAN
#include "PatchThread.h"
#include <cstdio>
#include <cstdlib>
static void Check(bool ok){if(!ok)std::exit(1);}
static DWORD WINAPI Worker(void* event){WaitForSingleObject(event,10000);return 0;}
int main(){
    LONG error=0;
    Check(!OpenLivePatchThread(0,error)&&error==0);
    HANDLE event=CreateEventW(nullptr,TRUE,FALSE,nullptr);Check(event!=nullptr);
    DWORD id=0;HANDLE thread=CreateThread(nullptr,0,Worker,event,0,&id);Check(thread!=nullptr);
    HANDLE live=OpenLivePatchThread(id,error);Check(live&&error==0);CloseHandle(live);
    SetEvent(event);Check(WaitForSingleObject(thread,10000)==WAIT_OBJECT_0);
    Check(!OpenLivePatchThread(id,error)&&error==0);
    CloseHandle(thread);CloseHandle(event);
    Check(!OpenLivePatchThread(id,error)&&error==0);
    std::puts("PASS: live, terminated, disappeared and invalid snapshot entries; no game process touched");
}
