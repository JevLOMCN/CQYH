#pragma once
// Include AutoSkillPriorityPolicy.h globally and this implementation after
// AutoSkillMountPatch.h's guard helpers. No overlap with its three detours.
struct AutoPriorityVector {float x,y,z;};
using PriorityNativeAddFn=void(__fastcall*)(void*,void*,void*,const AutoPriorityVector&,int,int);
PriorityNativeAddFn g_priorityNativeAdd{};
// Independent mounted bridge owns validated pending requests/lifetime. Null
// means retain original behavior. No UObject pointer is cached by this patch.
using PriorityManualBridgeFn=bool(*)(void*,void*,void*,const AutoPriorityVector&,int,int,int);
PriorityManualBridgeFn g_priorityExistingPendingBridge{},g_priorityMountedBridge{},g_priorityReserveBridge{};
using PriorityCompleteFn=void(*)(ws::visual::AutoAdmission,int);
PriorityCompleteFn g_priorityCompleteBridge{};
thread_local bool g_priorityAdmission{},g_priorityReplay{};
struct PriorityScriptArguments { bool script{}; int targetActorType{}; bool primaryDynamic{}; };
thread_local PriorityScriptArguments g_priorityScriptArguments{};
using PriorityScriptReplayFn=void(*)(void*,void*,void*,const AutoPriorityVector&,int,int,PriorityScriptArguments);
PriorityScriptReplayFn g_priorityScriptReplay{};
void (*g_priorityAdmissionTrace)(const char*,void*,void*,void*){};
bool (*g_priorityAutomaticSource)(){};
bool (*g_priorityAutomaticTarget)(void*,void*&){};
bool (*g_priorityAsyncAutomatic)(void*,void*){};
void (*g_priorityAutomaticConsumed)(){};
void (*g_priorityManualObserved)(){};
void ReplayPriorityManual(void* self,void* ability,void* target,const AutoPriorityVector& point,int replace,int templateID){
    const bool previous=g_priorityReplay;g_priorityReplay=true;
    g_priorityNativeAdd(self,ability,target,point,replace,templateID);g_priorityReplay=previous;
}
int PriorityCommands(void* self,unsigned char kind){
    using Fn=int(__fastcall*)(void*,unsigned char);auto vt=Field<void*>(self,0);
    auto method=InImage(vt)?Field<void*>(vt,0xb48):nullptr;
    return InImage(method)?reinterpret_cast<Fn>(method)(self,kind):-1;
}
bool PriorityNativeCanUse(void* self){
    using Fn=int(__fastcall*)(void*);auto pawn=Field<void*>(self,0x248);
    auto vt=Field<void*>(pawn,0);auto method=InImage(vt)?Field<void*>(vt,0xb28):nullptr;
    return InImage(method)&&reinterpret_cast<Fn>(method)(pawn)!=0;
}
int PriorityPracticeDue(void* mir){
    if(!Readable(mir,0x34))return 0;
    return ws::visual::DueNativePractice(
        {Field<unsigned short>(mir,0x1c),Field<int>(mir,0x2c)!=0,Field<float>(mir,0x24)},
        {Field<unsigned short>(mir,0x1e),Field<int>(mir,0x30)!=0,Field<float>(mir,0x28)});
}
int PriorityAbilityID(void* ability){
    using Fn=int(__fastcall*)(void*);if(!Readable(ability,0x70))return 0;
    auto interface=static_cast<unsigned char*>(ability)+0x68;auto vt=Field<void*>(interface,0);
    auto fn=InImage(vt)?Field<void*>(vt,0x10):nullptr;
    return InImage(fn)?reinterpret_cast<Fn>(fn)(interface):0;
}
int PriorityTotalCommands(void* self){
    auto queue=Field<void*>(self,0x780);if(!Readable(queue,0x74))return -1;
    const int count=Field<int>(queue,0x6c),capacity=Field<int>(queue,0x70);
    return count>=0&&count<=capacity&&capacity<=4096?count:-1;
}
bool HandlePriorityManual(void* self,void* ability,void* target,const AutoPriorityVector& point,int replace,int templateID){
    if(g_priorityAutomaticSource&&g_priorityAutomaticSource())return false;
    if(!g_priorityReplay&&!g_priorityAdmission&&g_priorityAsyncAutomatic
        &&g_priorityAsyncAutomatic(self,ability))return false;
    if(!g_priorityReplay&&!g_priorityAdmission&&g_priorityManualObserved)g_priorityManualObserved();
    const auto guard=ReadAutoSkillGuard();
    const bool main=self&&self==Field<void*>(g_base,0x253e608);
    // Mount abilities must reach NativeAdd unchanged. Both generic pending
    // bridges otherwise classify any mounted input as a request to dismount.
    if(main&&guard.readable&&guard.mounted&&cqyh::mount::IsMountedActiveSkill(PriorityAbilityID(ability)))return false;
    if(!g_priorityReplay&&!g_priorityAdmission&&main&&g_priorityExistingPendingBridge
        &&g_priorityExistingPendingBridge(self,ability,target,point,replace,templateID,0))return true;
    if(!g_priorityReplay&&!g_priorityAdmission&&main&&guard.readable&&guard.mounted&&g_priorityMountedBridge
        &&g_priorityMountedBridge(self,ability,target,point,replace,templateID,0))return true;
    // Manual admission never starts a different automatic spell. Automatic
    // selection is offered only at the idle frame boundary by the pending pump.

    return false;
}
void __fastcall PriorityNativeAddHook(void* self,void* ability,void* target,const AutoPriorityVector& point,int replace,int templateID){
    if(g_priorityAdmissionTrace)g_priorityAdmissionTrace("native-add",self,ability,target);
    if(!g_priorityReplay&&g_priorityAsyncAutomatic&&g_priorityAsyncAutomatic(self,ability)){
        if(g_priorityAutomaticTarget&&!g_priorityAutomaticTarget(ability,target)){if(g_priorityAutomaticConsumed)g_priorityAutomaticConsumed();return;}
        const bool previous=g_priorityReplay;g_priorityReplay=true;
        g_priorityNativeAdd(self,ability,target,point,replace,templateID);g_priorityReplay=previous;
        if(g_priorityAutomaticConsumed)g_priorityAutomaticConsumed();return;
    }
    if(g_priorityAutomaticSource&&g_priorityAutomaticSource()&&g_priorityAutomaticTarget&&!g_priorityAutomaticTarget(ability,target))return;
    if(HandlePriorityManual(self,ability,target,point,replace,templateID))return;
    g_priorityNativeAdd(self,ability,target,point,replace,templateID);
}
bool PrepareAutoSkillPriorityPatch(){
    const unsigned char add[]={0x48,0x8b,0xc4,0x4c,0x89,0x48,0x20,0x55,0x57,0x41,0x54,0x41,0x56,0x41,0x57,0x48};
    const unsigned char singleton[]={0x48,0x8d,0x0d,0xc0,0x0a,0xed,0x01};
    const unsigned char practice[]={0x48,0x89,0x5c,0x24,0x18,0x55,0x56,0x57,0x48,0x83,0xec,0x40};
    if(!SignatureAt(0x11a6c20,add,sizeof(add))||!SignatureAt(0x11bbe89,singleton,sizeof(singleton))
        ||!SignatureAt(0x11c65c0,practice,sizeof(practice))){
        Log("native auto priority rejected: pinned admission/singleton signatures differ");return false;}
    g_priorityNativeAdd=reinterpret_cast<PriorityNativeAddFn>(g_base+0x11a6c20);return true;
}
LONG AttachAutoSkillPriorityPatch(){
    return g_priorityNativeAdd?DetourAttach(reinterpret_cast<PVOID*>(&g_priorityNativeAdd),reinterpret_cast<PVOID>(PriorityNativeAddHook)):ERROR_INVALID_ADDRESS;
}
