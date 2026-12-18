#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static volatile LONG ready;
extern "C" __declspec(dllexport) DWORD WINAPI WsVisualPatchStart() {
    HMODULE original = GetModuleHandleW(L"dll1.dll");
    auto flags = original ? reinterpret_cast<LONG(*)()>(GetProcAddress(original,"TestDll1Flags")) : nullptr;
    if (!flags || flags() != 3) return ERROR_INVALID_STATE;
    InterlockedExchange(&ready, 1); return ERROR_SUCCESS;
}
extern "C" __declspec(dllexport) LONG TestVisualReady() { return InterlockedCompareExchange(&ready, 0, 0); }
