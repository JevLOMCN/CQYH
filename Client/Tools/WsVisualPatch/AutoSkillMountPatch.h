#pragma once
// Include AutoSkillMountPolicy.h globally first; this implementation belongs
// inside WsVisualPatch's private namespace after g_base/Readable/Field/Log.
using NativeAutoBuffFn=int(__fastcall*)(void*);
using NativeAutoPracticeFn=void(__fastcall*)(void*,int);
using NativePracticeClearFn=void(__fastcall*)(void*,void*);
NativeAutoBuffFn g_nativeAutoBuff{};
NativeAutoPracticeFn g_nativeAutoPractice{};
NativePracticeClearFn g_nativePracticeClear{};
thread_local unsigned g_nativeAutomaticDepth{};
bool (*g_autoPendingWait)(){};
void (*g_nativeAutoTrace)(void*,int,bool){};
void (*g_nativePracticePublished)(void*,int){};
bool (*g_nativePracticeClearOwned)(){};
struct NativeAutomaticScope { NativeAutomaticScope(){++g_nativeAutomaticDepth;} ~NativeAutomaticScope(){--g_nativeAutomaticDepth;} };

ws::visual::AutoSkillGuardState ReadAutoSkillGuard()
{
    ws::visual::AutoSkillGuardState result{};
    using PlayerFn=void*(__fastcall*)(void*);
    auto player=reinterpret_cast<PlayerFn>(g_base+0x10f8d30)(g_base+0x3056fd0);
    if(!Readable(player,0x664))return result;
    auto attributes=Field<void*>(player,0x65c);
    if(!Readable(attributes,0x23c)||!Readable(g_base+0x253e61c,8))return result;
    result.readable=true;
    // Actual1263B22 writes the selected mount here;12640B0 clears it.
    result.mounted=Field<int>(attributes,0x238)>0;
    // The actual automatic-practice helper11C6620/28 checks these same fields.
    result.queuedActions=Field<int>(g_base,0x253e61c);
    result.cannotInterrupt=Field<int>(g_base,0x253e620);
    auto controller=Field<void*>(g_base,0x253e608);
    if(!Readable(controller,0x984)){result.readable=false;return result;}
    //974 is the0.3s input/candidate debounce (11A44DA/11BFCE6), not
    //an admission gate in native NativeAdd/Waiting. Never treat it as a cast.
    result.recoveryBusy=Field<int>(controller,0x970)>0
        ||!(Field<float>(controller,0x978)<=0.f)
        ||!(Field<float>(controller,0x97c)<=0.f)||!(Field<float>(controller,0x980)<=0.f);
    return result;
}
bool BlockNativeAutoSkill(std::uintptr_t returnRva,ws::visual::AutoSkillSource expected)
{
    const auto source=ws::visual::AutoSkillCaller(returnRva);
    if(source!=expected)return false;
    if(g_autoPendingWait&&g_autoPendingWait())return true;
    const auto state=ReadAutoSkillGuard();
    if(!ws::visual::SuppressAutomaticSkill(source,state))return false;
    static LONG budget=32;
    if(InterlockedDecrement(&budget)>=0){
        char line[180]{};sprintf_s(line,
            "native auto deferred: source=%d mounted=%d actions=%d critical=%d readable=%d",
            int(source),state.mounted?1:0,state.queuedActions,state.cannotInterrupt,state.readable?1:0);
        Log(line);
    }
    return true;
}
int __fastcall NativeAutoBuffHook(void* self)
{
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress())-reinterpret_cast<std::uintptr_t>(g_base);
    if(BlockNativeAutoSkill(caller,ws::visual::AutoSkillSource::Buff)){
        if(g_nativeAutoTrace)g_nativeAutoTrace(self,0,true);return 0;
    }
    NativeAutomaticScope scope;auto result=g_nativeAutoBuff(self);
    if(g_nativeAutoTrace)g_nativeAutoTrace(self,result,false);return result;
}
void __fastcall NativeAutoPracticeHook(void* self,int abilityID)
{
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress())-reinterpret_cast<std::uintptr_t>(g_base);
    if(BlockNativeAutoSkill(caller,ws::visual::AutoSkillSource::Practice))return;
    auto before=Field<void*>(g_base,0x253e790);
    NativeAutomaticScope scope;g_nativeAutoPractice(self,abilityID);
    if(g_nativePracticePublished&&Field<void*>(g_base,0x253e790)!=before)
        g_nativePracticePublished(self,abilityID);
}
void __fastcall NativePracticeClearHook(void* self,void* ability)
{
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress())-reinterpret_cast<std::uintptr_t>(g_base);
    if(ws::visual::AutoSkillCaller(caller)==ws::visual::AutoSkillSource::DelayedPracticeClear){
        // NULL clear resets only the published desire. Permit it for our own
        // automatic intent even during its cast; never clear a newer manual one.
        if(!g_nativePracticeClearOwned||!g_nativePracticeClearOwned())return;
    }
    // Normal/manual cancellation, mouse release and every other native caller
    // keep the existing behavior. No skillID is used to guess request origin.
    g_nativePracticeClear(self,ability);
}
bool PrepareAutoSkillMountPatch()
{
    struct Site{std::uintptr_t rva;unsigned char bytes[16];};
    constexpr Site sites[]={
        {0x11c0d90,{0x48,0x83,0x79,0x08,0x00,0x74,0x0b,0x48,0x8b,0x49,0x08,0x48,0x8b,0x01,0x48,0xff}},
        {0x11c65c0,{0x48,0x89,0x5c,0x24,0x18,0x55,0x56,0x57,0x48,0x83,0xec,0x40,0x8b,0x05,0x8a,0x1e}},
        {0x11be830,{0x40,0x57,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff,0x48}}};
    for(const auto& site:sites)
        if(!Readable(g_base+site.rva,sizeof(site.bytes))||memcmp(g_base+site.rva,site.bytes,sizeof(site.bytes))!=0){
            Log("native auto skill signature mismatch; guard not installed");return false;
        }
    g_nativeAutoBuff=reinterpret_cast<NativeAutoBuffFn>(g_base+sites[0].rva);
    g_nativeAutoPractice=reinterpret_cast<NativeAutoPracticeFn>(g_base+sites[1].rva);
    g_nativePracticeClear=reinterpret_cast<NativePracticeClearFn>(g_base+sites[2].rva);
    return true;
}
LONG AttachAutoSkillMountPatch()
{
    if(!g_nativeAutoBuff||!g_nativeAutoPractice||!g_nativePracticeClear)return ERROR_INVALID_ADDRESS;
    auto result=DetourAttach(reinterpret_cast<PVOID*>(&g_nativeAutoBuff),reinterpret_cast<PVOID>(NativeAutoBuffHook));
    if(result!=NO_ERROR)return result;
    result=DetourAttach(reinterpret_cast<PVOID*>(&g_nativeAutoPractice),reinterpret_cast<PVOID>(NativeAutoPracticeHook));
    if(result!=NO_ERROR)return result;
    return DetourAttach(reinterpret_cast<PVOID*>(&g_nativePracticeClear),reinterpret_cast<PVOID>(NativePracticeClearHook));
}
