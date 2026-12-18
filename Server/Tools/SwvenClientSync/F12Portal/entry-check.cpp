#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include "D:/login-dotnet8/SwvenAdapter/Native/OwnedF12Entry.h"
#pragma comment(lib,"crypt32.lib")
int main(){int n=0;auto c=[&](bool x){if(!x)ExitProcess(1);++n;};c(owned_f12::NamesAllowed(L"Assist",L"GameAssist"));c(owned_f12::NamesAllowed(L"GameAssist",L"GameAssist"));c(!owned_f12::NamesAllowed(L"Custom",L"GameAssist"));c(!owned_f12::NamesAllowed(L"Assist",L"Unknown"));c(owned_f12::OffsetsAllowed(0x100,0x200));c(!owned_f12::OffsetsAllowed(0x100,0x100));c(!owned_f12::OffsetsAllowed(0x68,0x200));c(!owned_f12::OffsetsAllowed(0x100,0x4000));c(!owned_f12::OffsetsAllowed(0x101,0x200));printf("PASS %d F12 entry name/layout guards. Actual runtime reflection/UI pending.\n",n);}
