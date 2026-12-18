#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <iostream>
#include "AutoSkillMountPolicy.h"
#include "AutoSkillPriorityPolicy.h"
namespace {
unsigned char* g_base{};bool autoEnabled{},canUse=true;int commands{},originalCalls{},lastReplace{},buffCalls{},bridged{},abilityID=123;
ws::visual::AutoSkillGuardState guard{true,false,0,0};
unsigned char controller[0x800]{},pawn[8]{},queue[0x80]{},controllerVT[0xc00]{},pawnVT[0xc00]{},desired[0x70]{},desiredVT[0x20]{};
void Log(const char*){}
bool Readable(const void* p,std::size_t n){return p&&n;}
bool InImage(const void* p){return p!=nullptr;}
template<class T>T Field(const void* p,std::size_t off){T out{};if(p)memcpy(&out,static_cast<const unsigned char*>(p)+off,sizeof(out));return out;}
bool SignatureAt(std::uintptr_t at,const unsigned char* p,std::size_t n){return !memcmp(g_base+at,p,n);}
ws::visual::AutoSkillGuardState ReadAutoSkillGuard(){return guard;}
LONG DetourAttach(PVOID*,PVOID){return 0;}
#include "AutoSkillPriorityPatch.h"
int __fastcall GetCommands(void*,unsigned char){return commands;}
int __fastcall CanUse(void*){return canUse?1:0;}
int __fastcall Buff(void*){++buffCalls;if(autoEnabled)++commands;return autoEnabled?1:0;}
int __fastcall AbilityID(void* interface){assert(interface==desired+0x68);return abilityID;}
void __fastcall Practice(void*,int id){assert(id==123);void* p=desired;memcpy(g_base+0x253e790,&p,8);}
void __fastcall Original(void* self,void* ability,void* target,const AutoPriorityVector& v,int replace,int id){
    assert(self==controller&&ability==desired&&target==reinterpret_cast<void*>(0x456));
    assert(v.x==1&&v.y==2&&v.z==3&&id==789);++originalCalls;lastReplace=replace;
}
bool Bridge(void*,void*,void*,const AutoPriorityVector&,int,int,int due){++bridged;assert(due==0||due==123);return true;}
ws::visual::AutoAdmission completed{};
void Complete(ws::visual::AutoAdmission result,int){completed=result;if(result==ws::visual::AutoAdmission::None){AutoPriorityVector v{1,2,3};ReplayPriorityManual(controller,desired,reinterpret_cast<void*>(0x456),v,1,789);}}
void Pointer(void* where,void* value){memcpy(where,&value,8);}
int observed{},consumed{};void Observe(){++observed;}void Consume(){++consumed;}bool Async(void*,void*){return true;}
void Call(int replace=1){AutoPriorityVector v{1,2,3};PriorityNativeAddHook(controller,desired,reinterpret_cast<void*>(0x456),v,replace,789);}
void Reset(){observed=consumed=0;g_priorityManualObserved=Observe;g_priorityAutomaticConsumed=Consume;g_priorityAsyncAutomatic=nullptr;guard={true,false,0,0};autoEnabled=false;canUse=true;commands=originalCalls=buffCalls=bridged=0;g_priorityExistingPendingBridge=g_priorityMountedBridge=nullptr;g_priorityReserveBridge=Bridge;g_priorityCompleteBridge=Complete;g_priorityAdmission=g_priorityReplay=false;memset(g_base+0x308c950,0,0x40);memset(queue,0,sizeof(queue));int cap=32;memcpy(queue+0x70,&cap,4);}
}
int main(){
    g_base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x3100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));assert(g_base);
    Pointer(g_base+0x253e608,controller);Pointer(controller,controllerVT);Pointer(controller+0x248,pawn);Pointer(pawn,pawnVT);Pointer(controller+0x780,queue);
    Pointer(controllerVT+0xb48,reinterpret_cast<void*>(GetCommands));Pointer(pawnVT+0xb28,reinterpret_cast<void*>(CanUse));
    unsigned char code[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};void* f=reinterpret_cast<void*>(Buff);memcpy(code+2,&f,8);memcpy(g_base+0x11c0d90,code,sizeof(code));
    f=reinterpret_cast<void*>(Practice);memcpy(code+2,&f,8);memcpy(g_base+0x11c65c0,code,sizeof(code));Pointer(desired+0x68,desiredVT);Pointer(desiredVT+0x10,reinterpret_cast<void*>(AbilityID));
    g_priorityNativeAdd=Original;
    Reset();autoEnabled=true;Call();assert(buffCalls==0&&originalCalls==1&&commands==0);
    Reset();Call();assert(buffCalls==0&&originalCalls==1&&lastReplace==1);
    Reset();guard.cannotInterrupt=1;Call();assert(!buffCalls&&originalCalls==1&&lastReplace==1);
    Reset();guard.mounted=true;Call();assert(!buffCalls&&originalCalls==1);
    Reset();guard.mounted=true;g_priorityMountedBridge=Bridge;Call();assert(bridged==1&&!buffCalls&&!originalCalls);
    Reset();int nonAbilityQueueCount=1;memcpy(queue+0x6c,&nonAbilityQueueCount,4);Call();assert(!buffCalls&&originalCalls==1&&lastReplace==1);
    Reset();guard.queuedActions=1;Call();assert(!buffCalls&&originalCalls==1);
    Reset();canUse=false;Call();assert(!buffCalls&&originalCalls==1);
    Reset();Call(0);assert(!buffCalls&&originalCalls==1&&lastReplace==0);
    Reset();g_priorityAdmission=true;Call();assert(!buffCalls&&originalCalls==1);
    Reset();g_priorityReplay=true;Call();assert(!buffCalls&&originalCalls==1);
    Reset();g_priorityReserveBridge=nullptr;Call();assert(!buffCalls&&originalCalls==1);
    Reset();g_priorityCompleteBridge=nullptr;Call();assert(!buffCalls&&originalCalls==1);
    Reset();g_priorityExistingPendingBridge=Bridge;guard.cannotInterrupt=1;Call();assert(bridged==1&&!buffCalls&&!originalCalls);
    Reset();unsigned short id=123;int enabled=1;memcpy(g_base+0x308c950+0x1c,&id,2);memcpy(g_base+0x308c950+0x2c,&enabled,4);Call();assert(originalCalls==1&&buffCalls==0);
    Reset();Call();assert(observed==1&&consumed==0&&originalCalls==1);
    Reset();g_priorityAsyncAutomatic=Async;Call();assert(observed==0&&consumed==1&&originalCalls==1&&!buffCalls);
    for(int id:{45878,45986}){Reset();abilityID=id;guard.mounted=true;g_priorityExistingPendingBridge=g_priorityMountedBridge=Bridge;Call();assert(!bridged&&originalCalls==1&&!buffCalls);}
    VirtualFree(g_base,0,MEM_RELEASE);std::cout<<"19 actual-hook non-preemption/manual-forwarding/mount/queue/protected-state cases passed; no game process opened\n";
}
