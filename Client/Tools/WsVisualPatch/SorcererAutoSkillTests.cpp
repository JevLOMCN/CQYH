#include <windows.h>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include "AutoSkillMountPolicy.h"
namespace {
unsigned char* g_base;
int profession=6,allocations=0,constructors=0,initializations=0,originals=0;
bool failAllocation=false,clearOriginal=true;
void* owner=reinterpret_cast<void*>(0x1234);
void* NormalSpellOwner(void*){return owner;}
int NormalSpellClass(void*){return profession;}
template<class T>T Field(const void* p,std::size_t offset){T out{};std::memcpy(&out,static_cast<const unsigned char*>(p)+offset,sizeof(out));return out;}
void Log(const char*){}
bool SignatureAt(std::size_t rva,const unsigned char* bytes,std::size_t n){return !std::memcmp(g_base+rva,bytes,n);}
LONG DetourAttach(PVOID*,PVOID){return NO_ERROR;}
ws::visual::AutoSkillGuardState ReadAutoSkillGuard(){return {true,false,0,0};}
struct NativeAutomaticScope {};
#include "SorcererAutoSkillPatch.h"
void __fastcall Original(void* self){++originals;if(clearOriginal)std::memset(static_cast<unsigned char*>(self)+8,0,sizeof(void*));}
void* __fastcall Allocate(std::size_t bytes,unsigned alignment){++allocations;assert(bytes==0xc0&&alignment==16);return failAllocation?nullptr:std::calloc(1,bytes);}
void* __fastcall Construct(void* context){++constructors;return context;}
void __fastcall Initialize(void*){++initializations;}
void Jump(std::size_t rva,void* function){unsigned char jump[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};std::memcpy(jump+2,&function,8);std::memcpy(g_base+rva,jump,sizeof(jump));}
}
int main(){
    g_base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x3100000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));assert(g_base);
    const unsigned char init[]={0x40,0x57,0x48,0x83,0xec,0x30},ctor[]={0x40,0x53,0x48,0x83,0xec,0x30};
    const unsigned char ceiling[]={0x83,0xf8,0x05,0x0f,0x87,0x50,0x01,0,0};
    std::memcpy(g_base+0x11c2600,init,sizeof(init));std::memcpy(g_base+0x11c12c0,ctor,sizeof(ctor));std::memcpy(g_base+0x11c267d,ceiling,sizeof(ceiling));
    auto table=reinterpret_cast<void**>(g_base+0x1f33eb0);table[2]=g_base+0x4e3060;table[5]=g_base+0x11c46e0;table[6]=g_base+0x11c3270;
    assert(PrepareSorcererAutoSkillPatch());table[5]=nullptr;assert(!PrepareSorcererAutoSkillPatch());table[5]=g_base+0x11c46e0;
    Jump(0x842d0,reinterpret_cast<void*>(Allocate));Jump(0x11c12c0,reinterpret_cast<void*>(Construct));Jump(0x4e3060,reinterpret_cast<void*>(Initialize));
    g_sorcererAttackInit=Original;auto singleton=g_base+0x308c950;
    for(profession=-1;profession<=7;++profession){if(profession==6)continue;SorcererAttackInitHook(singleton);assert(allocations==0);}
    profession=6;SorcererAttackInitHook(singleton+64);assert(allocations==0);
    owner=nullptr;SorcererAttackInitHook(singleton);assert(allocations==0);owner=reinterpret_cast<void*>(0x1234);
    auto existing=owner;clearOriginal=false;std::memcpy(singleton+8,&existing,8);SorcererAttackInitHook(singleton);assert(Field<void*>(singleton,8)==existing&&allocations==0);clearOriginal=true;
    failAllocation=true;SorcererAttackInitHook(singleton);assert(allocations==1&&constructors==0&&!Field<void*>(singleton,8));failAllocation=false;
    SorcererAttackInitHook(singleton);auto context=Field<void*>(singleton,8);
    assert(context&&Field<void*>(context,0)==table&&allocations==2&&constructors==1&&initializations==1);
    assert(profession==6&&owner==existing&&originals==13);
    std::free(context);VirtualFree(g_base,0,MEM_RELEASE);
    std::puts("Sorcerer auto initializer: native routing, signatures, class isolation, ownership and allocation failure passed");
}
