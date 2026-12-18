#pragma once
#include <windows.h>
// Snapshot entries can disappear before OpenThread. Never enroll a reused
// foreign thread ID or a terminated thread in the Detours transaction.
inline HANDLE OpenLivePatchThread(DWORD id, LONG& error) {
    error=ERROR_SUCCESS;
    HANDLE h=OpenThread(THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT|THREAD_SET_CONTEXT|
                        THREAD_QUERY_INFORMATION|SYNCHRONIZE,FALSE,id);
    if(!h){const DWORD e=GetLastError();if(e!=ERROR_INVALID_PARAMETER)error=e;return nullptr;}
    const DWORD owner=GetProcessIdOfThread(h);
    if(!owner){error=GetLastError();CloseHandle(h);return nullptr;}
    if(owner!=GetCurrentProcessId()){CloseHandle(h);return nullptr;}
    const DWORD wait=WaitForSingleObject(h,0);
    if(wait==WAIT_OBJECT_0){CloseHandle(h);return nullptr;}
    if(wait!=WAIT_TIMEOUT){error=GetLastError();CloseHandle(h);return nullptr;}
    return h;
}
