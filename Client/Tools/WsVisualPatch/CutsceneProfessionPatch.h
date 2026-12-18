#pragma once

// Include CutsceneProfessionPolicy.h at file scope first. This implementation
// is included inside WsVisualPatch's existing private namespace, after its
// g_base/Readable/Log helpers. Root integrates into the existing transaction;
// this header never edits input, UI visibility, animation duration or quests.
using CutsceneProfessionFn=int(__fastcall*)(unsigned char,unsigned char);
CutsceneProfessionFn g_cutsceneProfession{};
using CutsceneSwitchFn=void(__fastcall*)(void*);
CutsceneSwitchFn g_cutsceneSwitch{};
thread_local void* g_cutsceneSwitchContext{};
constexpr std::uintptr_t kCutsceneProfessionRva=0x1253110;
constexpr std::uintptr_t kCutsceneSwitchRva=0x1253240;
constexpr unsigned char kCutsceneProfessionSignature[]={
    0x48,0x83,0xec,0x38,0x44,0x0f,0xb6,0xc9,
    0x41,0x83,0xf9,0x05,0x77,0x71,0x4c,0x8d};
constexpr unsigned char kCutsceneSwitchSignature[]={
    0x40,0x57,0x48,0x83,0xec,0x30,0x48,0xc7,
    0x44,0x24,0x20,0xfe,0xff,0xff,0xff,0x48};

int CutsceneOutputCount(void* self)
{
    if(!Readable(self,0x108))return 0;
    auto links=Field<void*>(self,0xf8);int count=Field<int>(self,0x100);
    return count>0&&count<=32&&Readable(links,std::size_t(count)*0x44)?count:0;
}

int __fastcall CutsceneProfessionHook(unsigned char profession,unsigned char gender)
{
    const int output=ws::visual::CutsceneProfessionOverride(profession,gender,
        CutsceneOutputCount(g_cutsceneSwitchContext));
    if(output<0)return g_cutsceneProfession(profession,gender);
    static LONG budget=24;
    if(InterlockedDecrement(&budget)>=0){
        char line[160]{};
        sprintf_s(line,"cinematic profession route: class=%u gender=%u authoredOutput=%d",
            unsigned(profession),unsigned(gender),output);
        Log(line);
    }
    return output;
}

bool QueueAuthoredGetBookCancel(void* self)
{
    // Exact missing branch in original1.05 and actualWS package, SHA256
    //40850FCB12881CFED29B68045B7C1F24BC63932D17334786558555AE0F0BAD6F.
    // No borrowed profession animation and no global input/UI state writes.
    auto target=g_find(nullptr,nullptr,
        L"Mir_Pb02_Cinematic.TheWorld.PersistentLevel.Main_Sequence.Sub_Sequence_2.SeqAct_SwitchPlayerClassGender",0);
    if(self!=target)return false;
    auto cleanup=g_find(nullptr,nullptr,
        L"Mir_Pb02_Cinematic.TheWorld.PersistentLevel.Main_Sequence.SeqAct_ActivateRemoteEvent_10",0);
    auto function=g_find(nullptr,nullptr,L"Engine.SequenceOp.ForceActivateInput",0);
    auto vt=cleanup?Field<void*>(cleanup,0):nullptr;
    auto process=InImage(vt)?Field<void*>(vt,0x220):nullptr;
    if(!cleanup||!function||!InImage(process)){
        Log("cinematic GetBookB missing authored CGCancel endpoint; no fallback executed");
        return false;
    }
    struct {int input;} params{0};
    using ProcessFn=void(__fastcall*)(void*,void*,void*,void*);
    reinterpret_cast<ProcessFn>(process)(cleanup,function,&params,nullptr);
    Log("cinematic GetBookB: missing Sorcerer branch; queued authored CGCancel cleanup (no quest/reward change)");
    return true;
}

void __fastcall CutsceneSwitchHook(void* self)
{
    struct Context {
        void* previous;
        Context(void* value):previous(g_cutsceneSwitchContext){g_cutsceneSwitchContext=value;}
        ~Context(){g_cutsceneSwitchContext=previous;}
    } context(self);
    g_cutsceneSwitch(self);
    if(CutsceneOutputCount(self)!=13)return;
    using PlayerFn=void*(__fastcall*)(void*);
    auto player=reinterpret_cast<PlayerFn>(g_base+0x10f8d30)(g_base+0x3056fd0);
    auto attributes=player?Field<void*>(player,0x65c):nullptr;
    if(Field<unsigned char>(attributes,0x8b)!=6)return;
    const auto gender=Field<unsigned char>(attributes,0x8c);
    if(gender==1||gender==2)QueueAuthoredGetBookCancel(self);
}

bool PrepareCutsceneProfessionPatch()
{
    auto target=g_base+kCutsceneProfessionRva;
    if(!Readable(target,sizeof(kCutsceneProfessionSignature))
        ||memcmp(target,kCutsceneProfessionSignature,sizeof(kCutsceneProfessionSignature))!=0){
        Log("cinematic profession signature mismatch; patch not installed");
        return false;
    }
    g_cutsceneProfession=reinterpret_cast<CutsceneProfessionFn>(target);
    auto caller=g_base+kCutsceneSwitchRva;
    if(!Readable(caller,sizeof(kCutsceneSwitchSignature))
        ||memcmp(caller,kCutsceneSwitchSignature,sizeof(kCutsceneSwitchSignature))!=0){
        Log("cinematic switch context signature mismatch; patch not installed");
        g_cutsceneProfession=nullptr;return false;
    }
    g_cutsceneSwitch=reinterpret_cast<CutsceneSwitchFn>(caller);
    return true;
}
LONG AttachCutsceneProfessionPatch()
{
    if(!g_cutsceneProfession||!g_cutsceneSwitch)return ERROR_INVALID_ADDRESS;
    auto result=DetourAttach(reinterpret_cast<PVOID*>(&g_cutsceneSwitch),reinterpret_cast<PVOID>(CutsceneSwitchHook));
    if(result!=NO_ERROR)return result;
    return DetourAttach(reinterpret_cast<PVOID*>(&g_cutsceneProfession),reinterpret_cast<PVOID>(CutsceneProfessionHook));
}
