#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <array>
#include "PreviewThunk.h"
#include "AppearanceEvent.h"
unsigned checks=0;
void Check(bool value,const char* text){++checks;if(!value){std::printf("FAIL: %s\n",text);ExitProcess(1);}}
int wmain(int argc,wchar_t** argv){
 for(int cls=-1;cls<=9;++cls)for(int gender=0;gender<=3;++gender){const auto event=ws::visual::AppearanceEvent(cls,gender);Check((event!=nullptr)==(cls==6&&(gender==1||gender==2)),"appearance event restricted to valid class6 sex");if(event)Check(wcscmp(event,gender==1?L"SO-M-END":L"SO-F-END")==0,"correct sex-specific END event");}
 auto page=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));Check(page!=nullptr,"mock executable page");
 constexpr wchar_t warrior[]=L"WA-",sorcerer[]=L"SO-";
 const unsigned char enter[]={0x8b,0xd1,0x83,0xea,0x05,0xe9,0x36,0,0,0};memcpy(page,enter,sizeof(enter));
 const unsigned char finish[]={0x4c,0x89,0xc0,0xc3};memcpy(page+0x20,finish,sizeof(finish));
 std::array<std::uint8_t,34> code{};
 Check(ws::visual::BuildPrefixThunk(code,reinterpret_cast<std::uintptr_t>(page+0x40),reinterpret_cast<std::uintptr_t>(page+0x20),reinterpret_cast<std::uintptr_t>(warrior),reinterpret_cast<std::uintptr_t>(sorcerer)),"build bounded relative thunk");
 memcpy(page+0x40,code.data(),code.size());DWORD old{};Check(VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old)!=0,"mock page RX");FlushInstructionCache(GetCurrentProcess(),page,4096);
 using Call=const wchar_t*(*)(int);for(int cls=-1;cls<=9;++cls)Check(wcscmp(reinterpret_cast<Call>(page)(cls),cls==6?sorcerer:warrior)==0,"only class6 selects SO");
 Check(wcscmp(warrior,L"WA-")==0,"global warrior prefix never edited");
 Check(!ws::visual::BuildPrefixThunk(code,0x100000000,0x300000000,1,2),"out-of-range branch rejected");
 Check(VirtualProtect(page,4096,PAGE_READWRITE,&old)!=0,"mock page editing");
 const unsigned char flagsEnter[]={0x8b,0xd1,0x83,0xea,0x05,0x9c,0x41,0x5a,0xe9,0x33,0,0,0};memcpy(page,flagsEnter,sizeof(flagsEnter));
 const unsigned char flagsFinish[]={0x9c,0x58,0x4c,0x31,0xd0,0xc3};memcpy(page+0x20,flagsFinish,sizeof(flagsFinish));
 Check(ws::visual::BuildPrefixThunk(code,reinterpret_cast<std::uintptr_t>(page+0x40),reinterpret_cast<std::uintptr_t>(page+0x20),reinterpret_cast<std::uintptr_t>(warrior),reinterpret_cast<std::uintptr_t>(sorcerer)),"rebuild flag-check thunk");
 memcpy(page+0x40,code.data(),code.size());VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old);FlushInstructionCache(GetCurrentProcess(),page,4096);
 using Flags=std::uint64_t(*)(int);for(int cls=-1;cls<=9;++cls)Check(reinterpret_cast<Flags>(page)(cls)==0,"all original condition flags preserved");
 VirtualFree(page,0,MEM_RELEASE);Check(argc==2,"candidate DLL argument");
 wchar_t root[MAX_PATH]{};GetModuleFileNameW(nullptr,root,MAX_PATH);auto slash=wcsrchr(root,L'\\');Check(slash!=nullptr,"test workspace");slash[1]=0;
 wchar_t dir[MAX_PATH]{},dll[MAX_PATH]{},ini[MAX_PATH]{},log[MAX_PATH]{};swprintf_s(dir,L"%spolicy-test-%lu",root,GetCurrentProcessId());CreateDirectoryW(dir,nullptr);
 swprintf_s(dll,L"%s\\ws_105_visual_patch.dll",dir);swprintf_s(ini,L"%s\\ws_105_visual_patch.ini",dir);swprintf_s(log,L"%s\\ws_105_visual_patch.log",dir);Check(CopyFileW(argv[1],dll,FALSE)!=0,"isolated policy DLL copy");
 WritePrivateProfileStringW(L"VisualPatch",L"Enabled",L"0",ini);auto module=LoadLibraryW(dll);Check(module!=nullptr,"load isolated DLL without patch side effects");
 using Start=DWORD(WINAPI*)();auto start=reinterpret_cast<Start>(GetProcAddress(module,"WsVisualPatchStart"));Check(start!=nullptr,"explicit exported start entry");
 Check(start()==ERROR_SERVICE_DISABLED,"disabled config makes no hook request");FreeLibrary(module);
 WritePrivateProfileStringW(L"VisualPatch",L"Enabled",L"1",ini);module=LoadLibraryW(dll);Check(module!=nullptr,"reload enabled policy DLL");start=reinterpret_cast<Start>(GetProcAddress(module,"WsVisualPatchStart"));
 Check(start&&start()==ERROR_REVISION_MISMATCH,"foreign executable refused");FreeLibrary(module);
 FILE* f{};_wfopen_s(&f,log,L"rb");Check(f!=nullptr,"disabled/rejection log created");char text[2048]{};if(f){fread(text,1,sizeof(text)-1,f);fclose(f);}Check(strstr(text,"disabled:")&&strstr(text,"rejected:"),"explicit disabled and rejection reasons");
 std::printf("%u preview patch policy/thunk checks passed; no game process was launched or modified\n",checks);return 0;
}
