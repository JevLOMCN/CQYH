#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static volatile LONG flags;
extern "C" __declspec(dllexport) void start_net() { InterlockedOr(&flags, 1); }
extern "C" __declspec(dllexport) void start_plugin() { InterlockedOr(&flags, 2); }
extern "C" __declspec(dllexport) LONG TestDll1Flags() { return InterlockedCompareExchange(&flags, 0, 0); }
