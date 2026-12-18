// Runs the real hook against synthetic executable stubs in this test process.
// Never opens a game process or reads/writes another process's memory.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <intrin.h>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <iostream>
#include "ChapterRewardContract.h"
namespace {
unsigned char* g_base{};
int profession=6,actorObject{};
bool actorPresent=true;
std::array<unsigned char,ws::chapter::NativeSize> original{};
void Log(const char*){}
bool Readable(const void* p,std::size_t n){return p&&n;}
bool SignatureAt(std::uintptr_t at,const unsigned char* p,std::size_t n){return !memcmp(g_base+at,p,n);}
bool WritePinned(std::uintptr_t at,const unsigned char* p,const unsigned char* next,std::size_t n){if(!SignatureAt(at,p,n))return false;memcpy(g_base+at,next,n);return true;}
int NormalSpellClass(void* p){return p==&actorObject?profession:-1;}
void* __fastcall FakeActor(void*){return actorPresent?&actorObject:nullptr;}
void* __fastcall FakeReputation(void*,int){return original.data();}
#include "ChapterRewardPatch.h"
void Jump(unsigned char* where,void* destination){unsigned char p[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};memcpy(p+2,&destination,8);memcpy(where,p,sizeof(p));}
void* Invoke(std::uintptr_t consumer,int force){
    // sub rsp,28; mov rax,hook; call rax; add rsp,28; ret. Return address is consumer,
    // exercising the hook's three allowed _ReturnAddress values.
    auto code=g_base+consumer-16;unsigned char stub[]={0x48,0x83,0xec,0x28,0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xd0,0x48,0x83,0xc4,0x28,0xc3};
    auto hook=reinterpret_cast<void*>(ChapterReputationHook);memcpy(stub+6,&hook,8);memcpy(code,stub,sizeof(stub));FlushInstructionCache(GetCurrentProcess(),code,sizeof(stub));
    using Fn=void*(__fastcall*)(void*,int);return reinterpret_cast<Fn>(code)(nullptr,force);
}
}
int main(){
    g_base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x1200000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));assert(g_base);
    Jump(g_base+0x10f8cf0,reinterpret_cast<void*>(FakeActor));g_chapterReputation=FakeReputation;
    int force=30;memcpy(original.data()+4,&force,4);auto before=original;
    for(auto caller:ws::chapter::Consumers){
        for(profession=0;profession<8;++profession){
            auto p=Invoke(caller,30);
            if(profession!=6)assert(p==original.data());
            else{assert(p!=original.data());std::int32_t first{},count{};memcpy(&first,static_cast<unsigned char*>(p)+0x110,4);memcpy(&count,static_cast<unsigned char*>(p)+0x1d0,4);assert(first==391&&count==1);}
            assert(original==before);
        }
    }
    profession=6;assert(Invoke(0xf18474,30)==original.data());
    assert(Invoke(ws::chapter::Consumers[0],31)==original.data());
    actorPresent=false;assert(Invoke(ws::chapter::Consumers[0],30)==original.data());
    VirtualFree(g_base,0,MEM_RELEASE);std::cout<<"Actual chapter hook: three consumer return addresses, eight professions, missing actor/force mismatch and original pointer isolation passed\n";
}
