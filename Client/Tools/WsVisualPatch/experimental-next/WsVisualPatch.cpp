#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <array>
#include <vector>
#include "detours.h"
#include "PreviewThunk.h"
#include "TargetProfile.h"
#include "AppearanceEvent.h"

namespace {
HMODULE g_self{}; unsigned char* g_base{}; wchar_t g_log[MAX_PATH]{},g_ini[MAX_PATH]{};
volatile LONG g_started{},g_result=ERROR_IO_PENDING; void* g_thunk{};
using CreateFn=void(__fastcall*)(void*,int,int,int,int);
using EnterFn=void(__fastcall*)(void*);
using SelectFn=void(__fastcall*)(void*,int,void*,void*);
using FindFn=void*(__fastcall*)(void*,void*,const wchar_t*,int);
using RefreshFn=void(__fastcall*)(void*,void*,void*,void*);
using PreviewFn=void*(__fastcall*)(void*);
CreateFn g_create{};EnterFn g_enter{};SelectFn g_select{};void* g_prefixOriginal{};
FindFn g_find{};RefreshFn g_refresh{};PreviewFn g_preview{};
thread_local bool g_inside{};
using AdvanceFn=void(__fastcall*)(); using EventFn=void(__fastcall*)(const unsigned long long*);
AdvanceFn g_advance{}; EventFn g_event{}; thread_local int g_advanceGender{};
constexpr std::uintptr_t kImageSize=0x35cb000;

void Log(const char* text){FILE* f{};if(g_log[0]&&_wfopen_s(&f,g_log,L"ab")==0&&f){fprintf(f,"[WSVisual] tid=%lu %s\n",GetCurrentThreadId(),text);fclose(f);}}
void Paths(){wchar_t path[MAX_PATH]{};if(!GetModuleFileNameW(g_self,path,MAX_PATH))return;auto slash=wcsrchr(path,L'\\');if(!slash)return;slash[1]=0;swprintf_s(g_log,L"%sws_105_visual_patch.log",path);swprintf_s(g_ini,L"%sws_105_visual_patch.ini",path);}
bool Readable(const void* p,std::size_t n){
    if(!p||!n)return false;auto first=reinterpret_cast<std::uintptr_t>(p);if(first+n<first)return false;
    while(n){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery(reinterpret_cast<void*>(first),&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
        auto end=reinterpret_cast<std::uintptr_t>(m.BaseAddress)+m.RegionSize;if(end<=first)return false;auto count=(end-first<n)?end-first:n;first+=count;n-=count;}
    return true;
}
template<class T> T Field(const void* p,std::size_t off){T out{};auto b=static_cast<const unsigned char*>(p)+off;if(Readable(b,sizeof(out)))memcpy(&out,b,sizeof(out));return out;}
bool InImage(const void* p){auto x=reinterpret_cast<std::uintptr_t>(p),b=reinterpret_cast<std::uintptr_t>(g_base);return x>=b&&x<b+kImageSize;}
bool Digest(const wchar_t* path,unsigned char (&out)[32]){
    BCRYPT_ALG_HANDLE alg{};BCRYPT_HASH_HANDLE hash{};HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);if(file==INVALID_HANDLE_VALUE)return false;
    bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0;
    if(ok)ok=BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0;
    unsigned char buffer[65536];DWORD got{};
    while(ok){if(!ReadFile(file,buffer,sizeof(buffer),&got,nullptr)){ok=false;break;}if(!got)break;ok=BCryptHashData(hash,buffer,got,0)>=0;}
    if(ok)ok=BCryptFinishHash(hash,out,sizeof(out),0)>=0;
    if(hash)BCryptDestroyHash(hash);if(alg)BCryptCloseAlgorithmProvider(alg,0);CloseHandle(file);return ok;
}
bool Target(){
    wchar_t path[MAX_PATH]{};if(!GetModuleFileNameW(nullptr,path,MAX_PATH))return false;auto name=wcsrchr(path,L'\\');name=name?name+1:path;
    if(_wcsicmp(name,L"MMOGame-Win64-Shipping.exe")!=0){Log("rejected: process filename is not the pinned Shipping target");return false;}
    auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(g_base);if(dos->e_magic!=IMAGE_DOS_SIGNATURE||dos->e_lfanew<0||dos->e_lfanew>4096)return false;
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(g_base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||nt->FileHeader.TimeDateStamp!=0x65098c6b||nt->OptionalHeader.SizeOfImage!=kImageSize){Log("rejected: PE identity mismatch");return false;}
    unsigned char sha[32]{};if(!Digest(path,sha)||memcmp(sha,ws::visual::kImageSha256,32)){Log("rejected: Shipping SHA256 mismatch");return false;}
    Log("optional SelectPreview hook disabled: preserving existing dll1 selection/fashion hooks");
    for(const auto& sig:ws::visual::kSignatures)if(strcmp(sig.name,"SelectPreview")!=0 && (!Readable(g_base+sig.rva,sig.size)||memcmp(g_base+sig.rva,sig.bytes,sig.size))){
        char text[160]{};sprintf_s(text,"rejected: %s RVA0x%X differs or is already hooked",sig.name,sig.rva);Log(text);return false;}
    constexpr wchar_t warrior[]=L"WA-";
    if(memcmp(g_base+0x1e81140,warrior,sizeof(warrior))){Log("rejected: immutable warrior prefix differs");return false;}
    return true;
}
void* NearPage(std::uintptr_t site){SYSTEM_INFO info{};GetSystemInfo(&info);auto gran=static_cast<std::uintptr_t>(info.dwAllocationGranularity);auto center=site&~(gran-1);
    for(std::uintptr_t delta=0;delta<0x7fff0000;delta+=gran){
        std::uintptr_t options[]={center+delta,center>delta?center-delta:0};
        for(auto address:options)if(address>=reinterpret_cast<std::uintptr_t>(info.lpMinimumApplicationAddress)&&address<=reinterpret_cast<std::uintptr_t>(info.lpMaximumApplicationAddress))
            if(auto p=VirtualAlloc(reinterpret_cast<void*>(address),4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE))return p;}
    return nullptr;
}
void* FindAvatar(int gender){
    const wchar_t* male[]={L"AvatarListData.Avatar_Player_14",L"AvatarListData.Avatar_Player_14.Avatar_Player_14",L"Avatar_Player_14",L"Avatar_Player_14.Avatar_Player_14",L"MMOContent.10_AVATAR.AvatarListData.Avatar_Player_14"};
    const wchar_t* female[]={L"AvatarListData.Avatar_Player_15",L"AvatarListData.Avatar_Player_15.Avatar_Player_15",L"Avatar_Player_15",L"Avatar_Player_15.Avatar_Player_15",L"MMOContent.10_AVATAR.AvatarListData.Avatar_Player_15"};
    void* found{};
    __try{auto klass=g_find(nullptr,nullptr,L"MMOGame.AvatarData",0);if(!klass)klass=g_find(nullptr,nullptr,L"AvatarData",0);
        const auto names=gender==2?female:male;for(unsigned i=0;i<5&&!found;++i){if(klass)found=g_find(klass,nullptr,names[i],0);if(!found)found=g_find(nullptr,nullptr,names[i],0);}}
    __except(EXCEPTION_EXECUTE_HANDLER){Log("avatar lookup rejected: engine exception");return nullptr;}
    return found;
}
bool Bind(void* actor,int gender){
    if(!actor||(gender!=1&&gender!=2))return false;bool changed=false;void* previous{};
    __try{
        auto table=Field<void**>(actor,0);if(!table||!InImage(table)||Field<void*>(table,0xa88)!=g_base+0x1257b20)return false;
        auto manager=Field<void*>(actor,0x97c);if(!manager||Field<void*>(manager,0x164)!=actor)return false;
        auto avatar=FindAvatar(gender);if(!avatar||!Readable(avatar,0xb8)) {Log("avatar unavailable: expected Avatar_Player14/15 resource is not loaded");return false;}
        using GetFn=void*(__fastcall*)(void*);auto getter=reinterpret_cast<GetFn>(g_base+0x1257b20);
        previous=getter(actor);if(Field<void*>(actor,0x5b4)!=previous)return false;
        int defaults=Field<int>(avatar,0xb4),live=Field<int>(manager,0x98);if(defaults<0||defaults>256||live<0||live>256)return false;
        if(previous!=avatar||(defaults>0&&live==0)){
            if(!Readable(static_cast<unsigned char*>(actor)+0x5b4,sizeof(void*)))return false;
            memcpy(static_cast<unsigned char*>(actor)+0x5b4,&avatar,sizeof(avatar));changed=true;g_refresh(actor,nullptr,nullptr,nullptr);
        }
        if(getter(actor)!=avatar)return false;
        manager=Field<void*>(actor,0x97c);if(!manager||Field<void*>(manager,0x164)!=actor)return false;
        auto bytes=static_cast<unsigned char*>(manager);bytes[0x16c]=6;bytes[0x16d]=static_cast<unsigned char>(gender);
        char text[192]{};sprintf_s(text,"preview avatar bound: gender=%d actor=%p target=%p refreshed=%d",gender,actor,avatar,changed?1:0);Log(text);return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){
        if(changed&&Readable(static_cast<unsigned char*>(actor)+0x5b4,sizeof(void*)))memcpy(static_cast<unsigned char*>(actor)+0x5b4,&previous,sizeof(previous));
        Log("avatar binding aborted: guarded engine exception");return false;
    }
}
void* PreviewActor(){void* actor{};__try{actor=g_preview(g_base+0x3056fd0);}__except(EXCEPTION_EXECUTE_HANDLER){Log("preview actor unavailable");}return actor;}
bool Idle(void* actor){
    bool resolved=false;
    __try{
        auto table=Field<void**>(actor,0);auto mesh=Field<void*>(actor,0x454);auto controller=Field<void*>(actor,0x9c4);auto animTable=Field<void**>(controller,0);
        if(!mesh||!controller||!table||!animTable||!InImage(table)||!InImage(animTable)||Field<void*>(table,0xc90)!=g_base+0x12621e0||Field<void*>(animTable,0x280)!=g_base+0x124c5e0)return false;
        auto idle1=Field<void*>(controller,0xa0),idle2=Field<void*>(controller,0xa8);
        if(Field<void*>(controller,0xec)!=mesh||!Field<void*>(controller,0x60)||!idle1||!idle2){using InitFn=void(__fastcall*)(void*,void*,void*);reinterpret_cast<InitFn>(g_base+0x124c5e0)(controller,mesh,actor);}
        idle1=Field<void*>(controller,0xa0);idle2=Field<void*>(controller,0xa8);if(!Field<void*>(controller,0x60)||!idle1||!idle2)return false;
        using NameFn=void*(__fastcall*)(unsigned long long*,const wchar_t*,int);using IdleFn=void(__fastcall*)(void*,unsigned long long,int);
        unsigned long long name=0;reinterpret_cast<NameFn>(g_base+0x10aab0)(&name,L"SelectModel",1);reinterpret_cast<IdleFn>(g_base+0x12621e0)(actor,name,1);
        resolved=(Field<unsigned long long>(idle1,0x128)==name&&Field<void*>(idle1,0x144))||(Field<unsigned long long>(idle2,0x128)==name&&Field<void*>(idle2,0x144));
    }__except(EXCEPTION_EXECUTE_HANDLER){Log("idle initialization aborted: guarded engine exception");return false;}
    Log(resolved?"preview idle SelectModel: sequence resolved":"preview idle SelectModel: sequence unavailable");return resolved;
}
void __fastcall CreateHook(void* panel,int profession,int gender,int previousProfession,int previousGender){
    if(profession!=6||g_inside){g_create(panel,profession,gender,previousProfession,previousGender);return;}
    g_inside=true;
    __try{
        bool before=Bind(PreviewActor(),gender);g_create(panel,profession,gender,previousProfession,previousGender);
        if(!before&&Bind(PreviewActor(),gender))g_create(panel,profession,gender,previousProfession,previousGender);
        char text[128]{};sprintf_s(text,"profession6 animation: SO branch, gender=%d global profession unchanged",gender);Log(text);
    }__finally{g_inside=false;}
}
void __fastcall EnterHook(void* state){g_enter(state);if(Field<int>(state,0x20)==6){auto actor=Field<void*>(state,0x58);if(Bind(actor,Field<int>(state,0x24)))Idle(actor);}}
void __fastcall SelectHook(void* state,int index,void* a,void* b){
    int profession=-1,gender=0;void* actor{};
    __try{auto list=Field<void*>(state,0x60);actor=Field<void*>(state,0x58);int count=Field<int>(list,0x7b0);auto records=Field<unsigned char*>(list,0x7a8);
        if(records&&index>=0&&index<count&&count<=9){auto row=records+static_cast<std::size_t>(index)*100;profession=Field<int>(row,0x20);gender=Field<int>(row,0x1c);if(profession==6)Bind(actor,gender);}}
    __except(EXCEPTION_EXECUTE_HANDLER){profession=-1;Log("role selection record rejected");}
    g_select(state,index,a,b);if(profession==6&&Bind(actor,gender))Idle(actor);
}
void __fastcall AppearanceEventHook(const unsigned long long* originalName){
    const int gender=g_advanceGender; g_advanceGender=0;
    const wchar_t* event=ws::visual::AppearanceEvent(6,gender);
    if(!event){g_event(originalName);return;}
    using NameFn=void*(__fastcall*)(unsigned long long*,const wchar_t*,int,int);
    unsigned long long replacement{};
    reinterpret_cast<NameFn>(g_base+0x10aab0)(&replacement,event,1,1);
    Log(gender==1?"appearance transition event: SO-M-END (profession remains 6)":"appearance transition event: SO-F-END (profession remains 6)");
    g_event(&replacement);
}
void __fastcall AdvanceHook(){
    const int previous=g_advanceGender;
    int profession=Field<int>(g_base,0x322d340),gender=Field<int>(g_base,0x322d344);
    g_advanceGender=ws::visual::AppearanceEvent(profession,gender)?gender:0;
    if(g_advanceGender)Log("profession6 Next: preserving native appearance state/UI flow");
    __try{g_advance();}__finally{g_advanceGender=previous;}
}
DWORD Install(){
    auto page=static_cast<unsigned char*>(NearPage(reinterpret_cast<std::uintptr_t>(g_base+0xf844bd)));if(!page)return ERROR_NOT_ENOUGH_MEMORY;
    const wchar_t sorcerer[]=L"SO-";memcpy(page+128,sorcerer,sizeof(sorcerer));std::array<std::uint8_t,34> code{};
    if(!ws::visual::BuildPrefixThunk(code,reinterpret_cast<std::uintptr_t>(page),reinterpret_cast<std::uintptr_t>(g_base+0xf844c4),reinterpret_cast<std::uintptr_t>(g_base+0x1e81140),reinterpret_cast<std::uintptr_t>(page+128))){VirtualFree(page,0,MEM_RELEASE);return ERROR_INVALID_ADDRESS;}
    memcpy(page,code.data(),code.size());DWORD protection{};if(!VirtualProtect(page,4096,PAGE_EXECUTE_READ,&protection)){auto err=GetLastError();VirtualFree(page,0,MEM_RELEASE);return err;}FlushInstructionCache(GetCurrentProcess(),page,4096);
    g_create=reinterpret_cast<CreateFn>(g_base+0xf84450);g_enter=reinterpret_cast<EnterFn>(g_base+0x12db880);g_select=reinterpret_cast<SelectFn>(g_base+0x12db4c0);g_prefixOriginal=g_base+0xf844bd;
    g_find=reinterpret_cast<FindFn>(g_base+0x112710);g_refresh=reinterpret_cast<RefreshFn>(g_base+0x12628e0);g_preview=reinterpret_cast<PreviewFn>(g_base+0x10f8cf0);
    g_advance=reinterpret_cast<AdvanceFn>(g_base+0xf85150);g_event=reinterpret_cast<EventFn>(g_base+0x10ff9f0);
    LONG error=DetourTransactionBegin();if(error){VirtualFree(page,0,MEM_RELEASE);return error;}
    std::vector<HANDLE> handles;HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
    if(snapshot==INVALID_HANDLE_VALUE)error=GetLastError();else{THREADENTRY32 entry{sizeof(entry)};
        if(Thread32First(snapshot,&entry))do{if(entry.th32OwnerProcessID!=GetCurrentProcessId()||entry.th32ThreadID==GetCurrentThreadId())continue;
            HANDLE h=OpenThread(THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT|THREAD_SET_CONTEXT|THREAD_QUERY_INFORMATION,FALSE,entry.th32ThreadID);
            if(!h){error=GetLastError();break;}handles.push_back(h);error=DetourUpdateThread(h);if(error)break;
        }while(Thread32Next(snapshot,&entry));CloseHandle(snapshot);}
    if(!error)error=DetourUpdateThread(GetCurrentThread());
    if(!error)error=DetourAttach(reinterpret_cast<PVOID*>(&g_create),reinterpret_cast<PVOID>(CreateHook));
    if(!error)error=DetourAttach(reinterpret_cast<PVOID*>(&g_enter),reinterpret_cast<PVOID>(EnterHook));
    // SelectPreview deliberately remains owned by existing dll1.dll; never overwrite or chain it.
    // Interior LEA is a complete seven-byte instruction. Detours owns its relocation/rollback in the same transaction.
    if(!error)error=DetourAttach(&g_prefixOriginal,page);
    if(!error)error=DetourAttach(reinterpret_cast<PVOID*>(&g_advance),reinterpret_cast<PVOID>(AdvanceHook));
    if(!error)error=DetourAttach(reinterpret_cast<PVOID*>(&g_event),reinterpret_cast<PVOID>(AppearanceEventHook));
    if(!error)error=DetourTransactionCommit();else DetourTransactionAbort();
    for(auto h:handles)CloseHandle(h);
    if(error){VirtualFree(page,0,MEM_RELEASE);return error;}
    g_thunk=page;HMODULE pin{};GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<const wchar_t*>(g_self),&pin);
    Log("installed: profession6 preview avatar14/15 + SO scene events + SelectModel idle; no network/global profession writes");return ERROR_SUCCESS;
}
}
extern "C" __declspec(dllexport) DWORD WINAPI WsVisualPatchStart(void){
    LONG previous=InterlockedCompareExchange(&g_started,1,0);if(previous)return previous==2?static_cast<DWORD>(g_result):ERROR_IO_PENDING;
    Paths();DWORD result=ERROR_REVISION_MISMATCH;
    if(GetPrivateProfileIntW(L"VisualPatch",L"Enabled",0,g_ini)!=1){Log("disabled: set [VisualPatch] Enabled=1 and restart to opt in");result=ERROR_SERVICE_DISABLED;}
    else{g_base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));if(g_base&&Target()){result=Install();if(result){char text[128]{};sprintf_s(text,"installation rejected/aborted: win32=%lu",result);Log(text);}}}
    InterlockedExchange(&g_result,static_cast<LONG>(result));InterlockedExchange(&g_started,2);return result;
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){g_self=module;DisableThreadLibraryCalls(module);}return TRUE;}
