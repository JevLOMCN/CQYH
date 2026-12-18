#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <iostream>
#include <limits>
#include "AutoSkillMountPolicy.h"
#include "AutoSkillPriorityPolicy.h"
#include "ManualPendingPolicy.h"
namespace {
unsigned char* g_base{};
unsigned char controller[0xa00]{},pawn[0xb00]{},targetActor[0xb00]{},queue[0x80]{},pawnVT[0xc00]{},controllerVT[0xc00]{},ability[0x500]{},abilityVT[0x20]{};
ws::visual::AutoSkillGuardState guard{true,false,0,0};
int state=4,commands{},replayed{},riding{},buffMode{},frameCalls{},abilityID=123;
bool targetPresent=true,abilityPresent=true,canUse=true;ULONGLONG now=100;
void Log(const char*){}
bool Readable(const void* p,std::size_t n){return p&&n;}
bool InImage(const void* p){return p!=nullptr;}
template<class T>T Field(const void* p,std::size_t off){T out{};if(p)memcpy(&out,static_cast<const unsigned char*>(p)+off,sizeof(out));return out;}
template<class T>void Put(void* p,std::size_t off,T value){memcpy(static_cast<unsigned char*>(p)+off,&value,sizeof(value));}
bool SignatureAt(std::uintptr_t at,const unsigned char* p,std::size_t n){return !memcmp(g_base+at,p,n);}
ws::visual::AutoSkillGuardState ReadAutoSkillGuard(){return guard;}
LONG DetourAttach(PVOID*,PVOID){return 0;}
#include "AutoSkillPriorityPatch.h"
ULONGLONG FakeNow(){return now;}
unsigned g_nativeAutomaticDepth{};
struct NativeAutomaticScope {NativeAutomaticScope(){++g_nativeAutomaticDepth;}~NativeAutomaticScope(){--g_nativeAutomaticDepth;}};
int(__fastcall* g_nativeAutoBuff)(void*){};
void(*g_nativePracticePublished)(void*,int){};
bool(*g_nativePracticeClearOwned)(){};
#define GetTickCount64 FakeNow
#include "ManualPendingPatch.h"
#undef GetTickCount64
unsigned char eventFunction[0x108]{},eventProperties[7][0xc0]{},eventFrame[0x50]{},eventLocals[64]{};
void* __fastcall FindEvent(void*,void*,const wchar_t* path,int){
    const wchar_t* names[]={L"InAbility",L"target",L"Point",L"bPopFrontCmd",L"TemplateID",L"targetActorType",L"bPrimAttackDynamicAbility"};
    auto name=wcsrchr(path,L'.');if(name)for(unsigned i=0;i<7;++i)if(!wcscmp(name+1,names[i]))return eventProperties[i];
    return eventFunction;
}
auto g_find=FindEvent;
#include "ManualSkillEventPatch.h"
int scriptCalls{};
void __fastcall ScriptOriginal(void* self,void* frame,void*){
    assert(self==controller&&Field<void*>(frame,0x14)==eventFunction);
    auto locals=Field<void*>(frame,0x2c);
    assert(ManualEventValue<int>(locals,5)==17);
    assert(ManualEventValue<unsigned>(locals,6)==8);
    assert(ManualEventValue<void*>(locals,0)==ability&&ManualEventValue<void*>(locals,1)==targetActor);
    ++scriptCalls;
}
void __fastcall ScriptEvent(void* self,void* fn,void* params,void*){
    assert(fn==eventFunction);unsigned char frame[0x50]{};
    Put(frame,0x14,fn);Put(frame,0x2c,params);ManualScriptInternalHook(self,frame,nullptr);
}
int __fastcall GetCommands(void*,unsigned char){return commands;}
int __fastcall CanUse(void*){return canUse?1:0;}
int __fastcall GetState(){return state;}
int __fastcall AbilityID(void* p){assert(p==ability+0x68);return abilityID;}
void* __fastcall FindAbility(void*,int id){return id==abilityID&&abilityPresent?ability:nullptr;}
void* __fastcall FindActor(void*,unsigned id){return id==100?pawn:id==200&&targetPresent?targetActor:nullptr;}
void* __fastcall Handler(){return reinterpret_cast<void*>(1);}
void __fastcall Ride(void* handler,int id){assert(handler==reinterpret_cast<void*>(1)&&id==-1);++riding;}
void __fastcall Frame(void*,float){++frameCalls;}
void __fastcall ChangeState(int next){state=next;}
void Busy(bool busy){guard.cannotInterrupt=busy?1:0;guard.queuedActions=busy?1:0;commands=busy?1:0;Put(queue,0x6c,busy?1:0);}
int __fastcall Buff(void*){if(buffMode)Busy(true);return buffMode;}
void __fastcall Practice(void*,int id){assert(id==123);Put(g_base,0x253e790,static_cast<void*>(ability));}
void __fastcall Original(void* self,void* a,void* target,const AutoPriorityVector& p,int replace,int id){
    assert(self==controller&&a==ability&&target==targetActor&&(replace==0||replace==1)&&id==789);
    assert(p.x==1&&p.y==2&&p.z==3);assert((!guard.mounted||cqyh::mount::IsMountedActiveSkill(abilityID))&&!guard.cannotInterrupt);
    ++replayed;
}
void Jump(std::size_t rva,void* target){unsigned char code[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};memcpy(code+2,&target,8);memcpy(g_base+rva,code,sizeof(code));}
void Reset(){
    guard={true,false,0,0};state=4;commands=replayed=riding=buffMode=frameCalls=0;now=100;abilityID=123;
    targetPresent=abilityPresent=canUse=true;g_pendingManualCount=0;g_pendingManualEpoch=0;g_pendingManualPumping=false;
    g_priorityReplay=g_priorityAdmission=false;g_priorityNativeAdd=Original;g_pendingFrame=Frame;g_pendingGameState=ChangeState;
    g_nativeAutoBuff=Buff;
    memset(controller+0x970,0,0x14);Put(queue,0x6c,0);Put(queue,0x70,32);
    Put(g_base,0x253e790,static_cast<void*>(nullptr));memset(g_base+0x308c950,0,0x40);
    EnableManualPendingBridges();
}
void Call(int replace=1){AutoPriorityVector point{1,2,3};PriorityNativeAddHook(controller,ability,targetActor,point,replace,789);}
void Tick(){++now;PendingManualFrameHook(nullptr,0.033f);}
}
int main(){
    g_base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x3100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));assert(g_base);
    Put(g_base,0x253e608,static_cast<void*>(controller));Put(g_base,0x253e600,static_cast<void*>(pawn));
    Put(controller,0x248,static_cast<void*>(pawn));Put(controller,0x780,static_cast<void*>(queue));Put(controller,0,static_cast<void*>(controllerVT));
    Put(pawn,0,static_cast<void*>(pawnVT));Put(pawn,0xa80,100u);Put(targetActor,0xa80,200u);
    Put(pawnVT,0xb28,reinterpret_cast<void*>(CanUse));Put(controllerVT,0xb48,reinterpret_cast<void*>(GetCommands));
    Put(ability,0x68,static_cast<void*>(abilityVT));Put(abilityVT,0x10,reinterpret_cast<void*>(AbilityID));
    Jump(0x10f6a10,reinterpret_cast<void*>(GetState));Jump(0x111e970,reinterpret_cast<void*>(FindAbility));Jump(0x11060f0,reinterpret_cast<void*>(FindActor));
    Jump(0xd33d40,reinterpret_cast<void*>(Handler));Jump(0xd38e80,reinterpret_cast<void*>(Ride));
    Jump(0x11c0d90,reinterpret_cast<void*>(Buff));Jump(0x11c65c0,reinterpret_cast<void*>(Practice));
    Reset();Call();assert(replayed==1&&g_pendingManualCount==0);
    for(int id:{45878,45986}){Reset();abilityID=id;guard.mounted=true;Call();Tick();assert(replayed==1&&!riding&&!g_pendingManualCount&&guard.mounted);}
    Reset();Busy(true);Call();assert(!replayed&&g_pendingManualCount==1);Tick();assert(!replayed);Busy(false);Tick();assert(replayed==1&&!g_pendingManualCount);
    Reset();Put(g_base+0x308c950,0x1c,static_cast<unsigned short>(123));Put(g_base+0x308c950,0x2c,1);Busy(true);Call();assert(!replayed&&g_pendingManualCount==1);Busy(true);Tick();assert(!replayed);Busy(false);Put(g_base,0x253e790,static_cast<void*>(nullptr));Tick();assert(replayed==1);
    Reset();guard.mounted=true;Call();assert(!riding&&!replayed&&g_pendingManualCount==1);Tick();assert(riding==1&&!replayed);Tick();assert(riding==1&&!replayed);guard.mounted=false;Busy(true);Tick();assert(!replayed);Busy(false);Tick();assert(replayed==1&&!g_pendingManualCount);
    Reset();guard.mounted=true;Call();Tick();now+=10000;Tick();assert(!replayed&&!g_pendingManualCount&&riding==1);
    Reset();Busy(true);Call();targetPresent=false;Busy(false);Tick();assert(!replayed&&!g_pendingManualCount);
    Reset();Busy(true);Call();abilityPresent=false;Busy(false);Tick();assert(!replayed&&!g_pendingManualCount);
    Reset();Busy(true);Call();Put(pawn,0xa80,101u);Busy(false);Tick();assert(!replayed&&!g_pendingManualCount);Put(pawn,0xa80,100u);
    Reset();Busy(true);Call();state=3;Tick();assert(!replayed&&!g_pendingManualCount&&g_pendingManualEpoch==1);
    // The fixture completes instantly: the real pre-frame and post-frame pumps
    // may each replay one request when the native FSM remains idle.
    Reset();Busy(true);Call();Call(0);Call(0);assert(g_pendingManualCount==3&&!replayed);Busy(false);Tick();assert(replayed==2&&g_pendingManualCount==1);Tick();assert(replayed==3&&!g_pendingManualCount);
    Reset();guard.mounted=true;Call(0);for(unsigned i=1;i<kPendingManualCapacity+4;++i)Call(0);assert(g_pendingManualCount==kPendingManualCapacity&&!replayed);guard.mounted=false;for(unsigned i=0;i<kPendingManualCapacity;++i)Tick();assert(replayed==kPendingManualCapacity&&!g_pendingManualCount);
    Reset();AutoPriorityVector bad{std::numeric_limits<float>::quiet_NaN(),2,3};assert(!ReservePriorityManualBridge(controller,ability,targetActor,bad,1,789,0)&&!g_pendingManualCount);
    Reset();Put(g_base+0x308c950,0x1c,static_cast<unsigned short>(123));Put(g_base+0x308c950,0x2c,1);Busy(true);Call();assert(!replayed);Busy(false);Tick();assert(replayed==1&&!g_pendingManualCount);
    Reset();Busy(true);Call();now+=30000;Tick();assert(!replayed&&!g_pendingManualCount&&guard.cannotInterrupt==1);
    Reset();guard.mounted=true;Call();Busy(true);Tick();assert(!riding);Busy(false);Tick();assert(riding==1);
    Reset();Busy(true);Call();PendingManualGameStateHook(3);PendingManualGameStateHook(4);Busy(false);Tick();assert(!replayed&&!g_pendingManualCount&&g_pendingManualEpoch==2);
    Reset();guard.mounted=true;Call();Tick();const auto accepted=g_pendingManual[0].progress.acceptedAt;
    for(unsigned i=0;i<100;++i){Call();Tick();}
    assert(g_pendingManualCount==1&&riding==1&&g_pendingManual[0].progress.acceptedAt==accepted);
    guard.mounted=false;Tick();assert(replayed==1&&!g_pendingManualCount);
    Reset();Put(g_base+0x308c950,0x1c,static_cast<unsigned short>(123));Put(g_base+0x308c950,0x2c,1);
    // An idle manual request no longer manufactures an automatic cast first.
    Call();assert(replayed==1&&!g_pendingManualCount);
    Call();assert(replayed==2&&!g_pendingManualCount);
    Tick();assert(replayed==2&&!g_pendingManualCount);
    // Real header: script locals survive auto admission and actual OffMount;
    // non-default bool masks and extra target/primary parameters are preserved.
    Put(eventFunction,0xf2,static_cast<unsigned short>(44));Put(eventFunction,0xf1,static_cast<unsigned char>(7));
    Put(eventFunction,0x100,static_cast<void*>(g_base+0xbbfc0));
    const int offsets[]={0,8,16,28,32,36,40};
    const int widths[]={8,8,12,4,4,4,4};
    for(unsigned i=0;i<7;++i){Put(eventProperties[i],0x40,static_cast<void*>(eventFunction));Put(eventProperties[i],0x80,std::uint64_t(0x80));Put(eventProperties[i],0x9c,offsets[i]);Put(eventProperties[i],0x78,1);Put(eventProperties[i],0x7c,widths[i]);}
    Put(eventProperties[3],0xb8,4u);Put(eventProperties[6],0xb8,8u);
    assert(ResolveManualSkillEvent());g_manualScriptInternal=ScriptOriginal;g_priorityScriptReplay=ReplayManualScriptEvent;
    Put(controllerVT,0x220,reinterpret_cast<void*>(ScriptEvent));Put(eventFrame,0x14,static_cast<void*>(eventFunction));Put(eventFrame,0x2c,static_cast<void*>(eventLocals));
    Put(eventLocals,0,static_cast<void*>(ability));Put(eventLocals,8,static_cast<void*>(targetActor));Put(eventLocals,16,AutoPriorityVector{1,2,3});
    Put(eventLocals,28,4u);Put(eventLocals,32,789);Put(eventLocals,36,17);Put(eventLocals,40,8u);
    Reset();scriptCalls=0;ManualScriptInternalHook(controller,eventFrame,nullptr);assert(scriptCalls==1&&!g_pendingManualCount&&!replayed);
    Reset();Busy(true);ManualScriptInternalHook(controller,eventFrame,nullptr);assert(scriptCalls==1&&g_pendingManualCount==1&&g_pendingManual[0].script.script);
    Busy(false);Tick();assert(scriptCalls==2&&!g_pendingManualCount&&!replayed);
    Reset();guard.mounted=true;ManualScriptInternalHook(controller,eventFrame,nullptr);Tick();assert(riding==1&&scriptCalls==2);
    guard.mounted=false;Tick();assert(scriptCalls==3&&!g_pendingManualCount&&!replayed);
    Reset();g_nativeAutomaticDepth=1;ManualScriptInternalHook(controller,eventFrame,nullptr);g_nativeAutomaticDepth=0;assert(scriptCalls==4&&!g_pendingManualCount);
    Reset();Busy(true);ManualScriptInternalHook(controller,eventFrame,nullptr);assert(g_pendingManualCount==1&&scriptCalls==4);Busy(false);Tick();assert(scriptCalls==5);
    VirtualFree(g_base,0,MEM_RELEASE);
    std::cout<<"20 pending lifecycle and 6 script ABI/entry/replay cases passed; no game process opened\n";
}
