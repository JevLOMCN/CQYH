#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
int wmain() {
    wchar_t path[MAX_PATH]; GetModuleFileNameW(nullptr,path,MAX_PATH);
    wchar_t* slash=wcsrchr(path,L'\\'); if(!slash)return 1; slash[1]=0;
    wcscat_s(path,L"libogg_64.dll");
    if(!LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS))return 2;
    for(int attempt=0;attempt<500;++attempt) {
        HMODULE patch=GetModuleHandleW(L"ws_105_visual_patch.dll");
        auto ready=patch?reinterpret_cast<LONG(*)()>(GetProcAddress(patch,"TestVisualReady")):nullptr;
        if(ready && ready()==1) { puts("PASS: proxy started fake dll1 network/UI before independent visual patch; no real client/plugin was loaded."); return 0; }
        Sleep(10);
    }
    fputs("FAIL: fixture initialization did not complete\n",stderr);return 3;
}
