#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include "LoaderExports.h"

namespace {
HMODULE selfModule;
wchar_t directory[MAX_PATH], logPath[MAX_PATH];
void Log(const char* message, DWORD error = 0) {
    FILE* file = nullptr;
    if (_wfopen_s(&file, logPath, L"a") == 0 && file) {
        fprintf(file, "[PluginLoader] pid=%lu %s error=%lu\n", GetCurrentProcessId(), message, error);
        fclose(file);
    }
}
DWORD WINAPI Start(void*) {
    DWORD length = GetModuleFileNameW(selfModule, directory, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return ERROR_FILENAME_EXCED_RANGE;
    wchar_t* slash = wcsrchr(directory, L'\\');
    if (!slash) return ERROR_BAD_PATHNAME;
    slash[1] = L'\0';
    swprintf_s(logPath, L"%sdll1_loader.log", directory);
    Log("starting");
    wchar_t path[MAX_PATH]; swprintf_s(path, L"%sdll1.dll", directory);
    HMODULE plugin = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!plugin) { const DWORD error = GetLastError(); Log("dll1 LoadLibrary failed", error); return error; }
    Log("dll1 loaded");
    auto net = reinterpret_cast<void(*)()>(GetProcAddress(plugin, "start_net"));
    auto ui = reinterpret_cast<void(*)()>(GetProcAddress(plugin, "start_plugin"));
    if (!net || !ui) { Log("required exports missing", ERROR_PROC_NOT_FOUND); return ERROR_PROC_NOT_FOUND; }
    __try { net(); Log("start_net called"); ui(); Log("start_plugin called"); }
    __except (EXCEPTION_EXECUTE_HANDLER) { Log("plugin initialization exception", GetExceptionCode()); return ERROR_DLL_INIT_FAILED; }

    // Fixed optional module in this loader's own directory. Never replace or unload dll1.
    swprintf_s(path, L"%sws_105_visual_patch.dll", directory);
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) { Log("optional visual patch not installed"); return ERROR_SUCCESS; }
    HMODULE visual = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!visual) { Log("visual patch LoadLibrary failed", GetLastError()); return ERROR_SUCCESS; }
    auto initialize = reinterpret_cast<DWORD (WINAPI*)()>(GetProcAddress(visual, "WsVisualPatchStart"));
    if (!initialize) { Log("visual patch export missing", ERROR_PROC_NOT_FOUND); return ERROR_SUCCESS; }
    // DLLs stay mapped for process lifetime, including rejection, to avoid unloading worker code.
    __try { const DWORD result = initialize(); Log("WsVisualPatchStart returned", result); }
    __except (EXCEPTION_EXECUTE_HANDLER) { Log("visual patch initialization exception", GetExceptionCode()); }
    return ERROR_SUCCESS;
}
}
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        selfModule = module;
        DisableThreadLibraryCalls(module);
        HANDLE thread = CreateThread(nullptr, 0, Start, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
