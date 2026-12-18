#pragma once
// Include policy globally, this implementation after AutoSkillPriorityPatch.h.
// All persistent requests are scalars. UObject references are re-resolved on
// the game thread before use; controller/pawn addresses are equality tokens.
struct PendingManualRequest {
    ws::visual::ManualPendingProgress progress{};
    AutoPriorityVector point{};
    int abilityID{},templateID{},replace{},dueID{};
    unsigned targetID{};
    bool oneFrame{};
    PriorityScriptArguments script{};
};
constexpr unsigned kPendingManualCapacity=16;
PendingManualRequest g_pendingManual[kPendingManualCapacity]{};
unsigned g_pendingManualCount{};
std::uint64_t g_pendingManualEpoch{};
bool g_pendingManualPumping{};
bool g_pendingAutomaticOffered{};
struct AutomaticPracticeIntent {int ability{};ws::visual::ManualPendingIdentity identity{};ULONGLONG at{};bool consumed{};};
AutomaticPracticeIntent g_automaticPractice{};
void (*g_pendingFramePrepare)(){};
using PendingFrameFn=void(__fastcall*)(void*,float);
PendingFrameFn g_pendingFrame{};
using PendingGameStateFn=void(__fastcall*)(int);
PendingGameStateFn g_pendingGameState{};

void PendingManualLog(const char* reason,int ability=0) {
    char line[192]{};sprintf_s(line,"native manual pending: %s ability=%d retained=%u",reason,ability,g_pendingManualCount);Log(line);
}
void PopPendingManual() {
    if(!g_pendingManualCount)return;
    for(unsigned i=1;i<g_pendingManualCount;++i)g_pendingManual[i-1]=g_pendingManual[i];
    g_pendingManual[--g_pendingManualCount]={};
    if(!g_pendingManualCount)g_pendingAutomaticOffered=false;
}
void ClearPendingManual(const char* reason) {
    if(g_pendingManualCount)PendingManualLog(reason,g_pendingManual[0].abilityID);
    g_pendingManualCount=0;g_pendingAutomaticOffered=false;g_automaticPractice={};
}
void* PendingFindAbility(int id) {
    using Fn=void*(__fastcall*)(void*,int);
    return id>0?reinterpret_cast<Fn>(g_base+0x111e970)(g_base+0x3056fd0,id):nullptr;
}
void* PendingFindActor(unsigned id) {
    using Fn=void*(__fastcall*)(void*,unsigned);
    return id?reinterpret_cast<Fn>(g_base+0x11060f0)(g_base+0x3056fd0,id):nullptr;
}
ws::visual::ManualPendingReadiness ReadPendingManualReadiness() {
    ws::visual::ManualPendingReadiness result{};
    using StateFn=int(__fastcall*)();
    result.inGame=reinterpret_cast<StateFn>(g_base+0x10f6a10)()==4;
    auto controller=Field<void*>(g_base,0x253e608);
    auto pawn=Field<void*>(g_base,0x253e600);
    if(!Readable(controller,0x984)||!Readable(pawn,0xa84)
        ||Field<void*>(controller,0x248)!=pawn)return result;
    const auto guard=ReadAutoSkillGuard();
    const auto role=Field<unsigned>(pawn,0xa80);
    if(!guard.readable||!role||PendingFindActor(role)!=pawn)return result;
    result.valid=true;result.mounted=guard.mounted;
    result.identity={role,reinterpret_cast<std::uintptr_t>(controller),reinterpret_cast<std::uintptr_t>(pawn),g_pendingManualEpoch};
    // These are precisely the original Waiting.Update and NativeAdd gates.
    result.idle=guard.queuedActions==0&&guard.cannotInterrupt==0&&!guard.recoveryBusy
        &&PriorityTotalCommands(controller)==0&&PriorityNativeCanUse(controller)
        &&Field<int>(controller,0x970)<=0&&Field<float>(controller,0x978)<=0
        &&Field<float>(controller,0x97c)<=0&&Field<float>(controller,0x980)<=0;
    return result;
}
bool PendingCombatSupport(int id){return id==1046||id==1047||id==1209||id==1212||id==1213||id==1214;}
bool PendingHeldBasicAttack(int id){return id==1030||id==2530||id==1530||id==2040||id==2041||id==3000||id==3200||id==3201||id==3217
    ||(id>=1430&&id<=1437)||id==1450||id==1451||id==1200||id==1600||id==1601||id==1602||id==1603||id==1604||id==1607;}
bool CapturePendingManual(void* self,void* ability,void* target,const AutoPriorityVector& point,
    int replace,int templateID,int dueID,ws::visual::ManualPendingKind kind) {
    const auto state=ReadPendingManualReadiness();
    if(!state.valid||!state.inGame||reinterpret_cast<std::uintptr_t>(self)!=state.identity.controller)return false;
    const int id=PriorityAbilityID(ability);
    if(id<=0||cqyh::mount::DoesNotRequireDismount(id)||PendingFindAbility(id)!=ability)return false;
    // A finite request can be retained without borrowing the caller's vector.
    if(!(point.x>=-100000000.f&&point.x<=100000000.f&&point.y>=-100000000.f&&point.y<=100000000.f
        &&point.z>=-100000000.f&&point.z<=100000000.f))return false;
    unsigned targetID=0;
    if(target) {
        if(!Readable(target,0xa84))return false;
        targetID=Field<unsigned>(target,0xa80);
        if(!targetID||PendingFindActor(targetID)!=target)return false;
    }
    // Repeated held attacks must not replace the explicit support key the
    // player just pressed while that attack was in recovery.
    if(g_pendingManualCount&&PendingCombatSupport(g_pendingManual[0].abilityID)
        &&PendingHeldBasicAttack(id))return true;
    // Native bPopFrontCmd means replace, not append. Mir2Attack can submit
    // the same held intent every frame while Riding is pending. Keep one
    // latest replacement and retain the original Riding deadline/sent flag.
    const bool replacing=g_pendingManualCount
        &&g_pendingManual[g_pendingManualCount-1].progress.kind!=ws::visual::ManualPendingKind::Reserved
        &&((replace&&g_pendingManual[g_pendingManualCount-1].replace)
            ||(state.mounted&&PendingHeldBasicAttack(id)
                &&PendingHeldBasicAttack(g_pendingManual[g_pendingManualCount-1].abilityID)));
    if(!replacing&&g_pendingManualCount>=kPendingManualCapacity) {
        PendingManualLog("bounded queue full; new request rejected",id);
        return kind!=ws::visual::ManualPendingKind::Reserved;
    }
    const auto previous=replacing?g_pendingManual[g_pendingManualCount-1].progress:ws::visual::ManualPendingProgress{};
    auto& request=g_pendingManual[replacing?g_pendingManualCount-1:g_pendingManualCount++];request={};
    request.progress={kind,state.identity,replacing?previous.acceptedAt:GetTickCount64(),replacing&&previous.ridingSent};
    request.point=point;request.abilityID=id;request.templateID=templateID;
    request.replace=replace;request.targetID=targetID;request.dueID=dueID;
    request.script=g_priorityScriptArguments;
    if(!replacing)PendingManualLog("request retained",id);return true;
}
bool ExistingPendingManualBridge(void* self,void* ability,void* target,const AutoPriorityVector& point,int replace,int templateID,int dueID) {
    const auto guard=ReadAutoSkillGuard();
    const int abilityID=PriorityAbilityID(ability);
    // The native controller owns held-attack chaining and its early queue
    // window. Waiting for all movement/recovery timers here creates an extra
    // gap after every strike. Only mounting or a retained support key needs us.
    if(PendingHeldBasicAttack(abilityID)&&guard.readable&&!guard.mounted
        &&!(g_pendingManualCount&&PendingCombatSupport(g_pendingManual[0].abilityID)))return false;
    if(!g_pendingManualCount&&(!guard.readable||ReadPendingManualReadiness().idle))return false;
    if(PriorityAbilityID(ability)==4587) {
        ClearPendingManual("explicit riding request superseded retained requests");return false;
    }
    return CapturePendingManual(self,ability,target,point,replace,templateID,dueID,
        ReadAutoSkillGuard().mounted?ws::visual::ManualPendingKind::Mounted:ws::visual::ManualPendingKind::Automatic);
}
bool MountedPendingManualBridge(void* self,void* ability,void* target,const AutoPriorityVector& point,int replace,int templateID,int dueID) {
    return CapturePendingManual(self,ability,target,point,replace,templateID,dueID,ws::visual::ManualPendingKind::Mounted);
}
bool ReservePriorityManualBridge(void* self,void* ability,void* target,const AutoPriorityVector& point,int replace,int templateID,int dueID) {
    return CapturePendingManual(self,ability,target,point,replace,templateID,dueID,ws::visual::ManualPendingKind::Reserved);
}
void PumpPendingManual();
void RecordAutomaticPractice(void*,int id) {
    const auto state=ReadPendingManualReadiness();
    auto ability=PendingFindAbility(id);
    if(!state.valid||!state.inGame||!ability||Field<void*>(g_base,0x253e790)!=ability)return;
    g_automaticPractice={id,state.identity,GetTickCount64(),!state.idle};
}
bool AutomaticPracticeMatches(void* self,void* ability) {
    const auto state=ReadPendingManualReadiness();
    return g_automaticPractice.ability>0&&GetTickCount64()-g_automaticPractice.at<=2000
        &&state.valid&&state.inGame&&reinterpret_cast<std::uintptr_t>(self)==state.identity.controller
        &&ws::visual::SameManualIdentity(g_automaticPractice.identity,state.identity)
        &&PendingFindAbility(g_automaticPractice.ability)==ability
        &&Field<void*>(g_base,0x253e790)==ability;
}
bool AdmitPendingPracticeIntent(void* self,void* ability) {
    return !g_automaticPractice.consumed&&AutomaticPracticeMatches(self,ability);
}
void ObserveNewManualIntent(){g_automaticPractice={};}
void ConsumeAutomaticPractice(){g_automaticPractice.consumed=true;g_pendingAutomaticOffered=true;}
bool ClearOwnedAutomaticPractice() {
    auto self=Field<void*>(g_base,0x253e608);auto ability=Field<void*>(g_base,0x253e790);
    const bool owned=AutomaticPracticeMatches(self,ability);g_automaticPractice={};return owned;
}
void CompletePriorityManualBridge(ws::visual::AutoAdmission admission,int dueID) {
    // Reservation and completion run synchronously on this thread; nested
    // NativeAdd calls are excluded by the admission TLS in the owning hook.
    if(!g_pendingManualCount)return;
    auto& request=g_pendingManual[g_pendingManualCount-1];
    if(request.progress.kind!=ws::visual::ManualPendingKind::Reserved)return;
    request.dueID=dueID;
    request.progress.kind=admission==ws::visual::AutoAdmission::DesireOnly
        ?ws::visual::ManualPendingKind::PracticeDesire:ws::visual::ManualPendingKind::Automatic;
    request.oneFrame=admission==ws::visual::AutoAdmission::DesireOnly;
    PumpPendingManual();
}
void PumpPendingManual() {
    if(g_pendingManualPumping||!g_pendingManualCount)return;
    struct Scope{Scope(){g_pendingManualPumping=true;}~Scope(){g_pendingManualPumping=false;}} scope;
    auto state=ReadPendingManualReadiness();auto& request=g_pendingManual[0];
    auto decision=ws::visual::AdvanceManualPending(request.progress,state,GetTickCount64());
    if(decision==ws::visual::ManualPendingDecision::CancelIdentity) {ClearPendingManual("scene, role, or native identity changed");return;}
    if(decision==ws::visual::ManualPendingDecision::CancelTimeout) {PendingManualLog("request expired without interrupting native action",request.abilityID);PopPendingManual();return;}
    if(request.progress.kind==ws::visual::ManualPendingKind::PracticeDesire) {
        if(request.oneFrame){request.oneFrame=false;return;}
        // The original FSM has now had a complete evaluation/action pass.
        // If cooldown/mana/target prevented the automatic intent from starting,
        // resume at idle instead of retaining manual input for ten seconds.
    }
    if(decision==ws::visual::ManualPendingDecision::StartRiding) {
        using Getter=void*(__fastcall*)();using Fn=void(__fastcall*)(void*,int);
        auto handler=reinterpret_cast<Getter>(g_base+0xd33d40)();
        if(!handler)return;
        request.progress.ridingSent=true;
        PendingManualLog("original Riding(-1) requested; waiting for actual OffMount",request.abilityID);
        reinterpret_cast<Fn>(g_base+0xd38e80)(handler,-1);return;
    }
    if(decision!=ws::visual::ManualPendingDecision::Replay)return;
    const auto copy=request;
    auto ability=PendingFindAbility(copy.abilityID);
    auto target=copy.targetID?PendingFindActor(copy.targetID):nullptr;
    if(!ability||PriorityAbilityID(ability)!=copy.abilityID||(copy.targetID&&!target)) {
        PendingManualLog("ability or target no longer resolves; request canceled",copy.abilityID);PopPendingManual();return;
    }
    PopPendingManual(); // Replay may synchronously execute native queue code.
    PendingManualLog("replaying retained request through original validation",copy.abilityID);
    if(copy.script.script&&g_priorityScriptReplay)
        g_priorityScriptReplay(reinterpret_cast<void*>(state.identity.controller),ability,target,copy.point,copy.replace,copy.templateID,copy.script);
    else ReplayPriorityManual(reinterpret_cast<void*>(state.identity.controller),ability,target,copy.point,copy.replace,copy.templateID);
}
void __fastcall PendingManualFrameHook(void* self,float delta) {
    if(g_pendingFramePrepare)g_pendingFramePrepare();
    if(g_pendingManualCount&&PendingCombatSupport(g_pendingManual[0].abilityID))g_pendingAutomaticOffered=true;
    // At most one automatic opportunity before the retained manual action.
    // This runs after the previous action/recovery ended, never in NativeAdd.
    if(g_pendingManualCount&&!g_pendingAutomaticOffered
        &&!PendingCombatSupport(g_pendingManual[0].abilityID)){
        const auto ready=ReadPendingManualReadiness();
        if(ready.valid&&ready.inGame&&ready.idle&&!ready.mounted){
            g_pendingAutomaticOffered=true;
            NativeAutomaticScope scope;
            if(g_nativeAutoBuff)g_nativeAutoBuff(g_base+0x308c950);
        }
    }
    // Admit a retained manual key before native held-attack repeat can fill
    // the next idle frame. Pump itself still enforces all native busy gates.
    PumpPendingManual();
    g_pendingFrame(self,delta);
    using StateFn=int(__fastcall*)();
    if(reinterpret_cast<StateFn>(g_base+0x10f6a10)()!=4) {
        ++g_pendingManualEpoch;ClearPendingManual("left in-game state");return;
    }
    PumpPendingManual();
}
void __fastcall PendingManualGameStateHook(int requested) {
    // Actual1133F50 is the only direct writer of GetCurrentGameState's
    // 322F81C state word. Observe transitions even while FSM.Update is gated
    // out during loading; never rely on a non-InGame frame being delivered.
    using StateFn=int(__fastcall*)();
    const int previous=reinterpret_cast<StateFn>(g_base+0x10f6a10)();
    if(previous!=requested){++g_pendingManualEpoch;ClearPendingManual("native game-state transition");}
    g_pendingGameState(requested);
}
bool PrepareManualPendingPatch() {
    const unsigned char frame[]={0x40,0x56,0x48,0x83,0xec,0x30,0x0f,0x29,0x74,0x24,0x20,0x48,0x8b,0xf1,0x0f,0x28};
    const unsigned char riding[]={0x85,0xd2,0x0f,0x89,0xad,0x00,0x00,0x00};
    const unsigned char change[]={0x40,0x53,0x48,0x83,0xec,0x30,0x3b,0x0d,0xc0,0xb8,0x0f,0x02,0x8b,0xd9,0x48,0xc7};
    if(!SignatureAt(0x11ba370,frame,sizeof(frame))||!SignatureAt(0xd38e80,riding,sizeof(riding))
        ||!SignatureAt(0x1133f50,change,sizeof(change))) {
        Log("manual pending rejected: pinned frame/riding signature mismatch");return false;
    }
    g_pendingFrame=reinterpret_cast<PendingFrameFn>(g_base+0x11ba370);
    g_pendingGameState=reinterpret_cast<PendingGameStateFn>(g_base+0x1133f50);
    return true;
}
LONG AttachManualPendingPatch() {
    if(!g_pendingFrame||!g_pendingGameState)return ERROR_INVALID_ADDRESS;
    auto result=DetourAttach(reinterpret_cast<PVOID*>(&g_pendingFrame),reinterpret_cast<PVOID>(PendingManualFrameHook));
    return result==NO_ERROR?DetourAttach(reinterpret_cast<PVOID*>(&g_pendingGameState),reinterpret_cast<PVOID>(PendingManualGameStateHook)):result;
}
void EnableManualPendingBridges() {
    g_priorityAsyncAutomatic=AdmitPendingPracticeIntent;
    g_priorityAutomaticConsumed=ConsumeAutomaticPractice;
    g_priorityManualObserved=ObserveNewManualIntent;
    g_nativePracticePublished=RecordAutomaticPractice;
    g_nativePracticeClearOwned=ClearOwnedAutomaticPractice;
    g_priorityExistingPendingBridge=ExistingPendingManualBridge;
    g_priorityMountedBridge=MountedPendingManualBridge;
    // Retired: no reserve/manual-entry automatic preemption.
}
