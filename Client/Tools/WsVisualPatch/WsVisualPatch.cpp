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
#include <intrin.h>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include <ctime>
#include "detours.h"
#include "PatchThread.h"
#include "PreviewThunk.h"
#include "TargetProfile.h"
#include "MpGlobePatch.h"
#include "NormalSpellPatch.h"
#include "YsAppearanceManifest.h"
#include "ChapterRewardContract.h"
#include "CutsceneProfessionPolicy.h"
#include "AutoSkillMountPolicy.h"
#include "AutoSkillPriorityPolicy.h"
#include "ManualPendingPolicy.h"
#include "AttributePanelContract.h"
#include "AttributeRangePolicy.h"
#include "HitDiagnosticContract.h"
#include "SorcererHitPolicy.h"
#include "../WsHandbookUi/HandbookSorcererPolicy.h"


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
using NormalSpellFn=void*(__fastcall*)(void*);
NormalSpellFn g_normalSpell{};
using PrimaryClassifyFn=int(__fastcall*)(void*,int);
PrimaryClassifyFn g_primaryClassify{};
using LeftMouseFn=void(__fastcall*)(void*,int);
LeftMouseFn g_leftMouse{};
thread_local int g_mouseCommand=-1;
thread_local void* g_mouseController{};
thread_local ws::visual::NormalSpellReleaseState g_normalRelease{};
thread_local bool g_inside{};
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
#include "IntegratedUiPatch.h"
// Shipping148c90: Init adds GoodsType3 at index0, GoodsType2 at index1,
// ProFilter at index2. FilterGoodsType uses0=all,1=usable,2=job-mask.
// Swap only the two label references in memory; keep the native filter logic.
void InstallMallFilterLabels(){
    if(GetPrivateProfileIntW(L"VisualPatch",L"MallFilterLabels",1,g_ini)==0)return;
    constexpr std::uintptr_t first=0xff0eaf,second=0xff0f37;
    const unsigned char a[]={0x48,0x8d,0x15,0x72,0xb1,0xeb,0x00};
    const unsigned char b[]={0x48,0x8d,0x15,0x32,0xb1,0xeb,0x00};
    // Targets become GoodsType2 / GoodsType3 respectively; RIP-relative offsets.
    const unsigned char fixedA[]={0x48,0x8d,0x15,0xba,0xb1,0xeb,0x00};
    const unsigned char fixedB[]={0x48,0x8d,0x15,0xea,0xb0,0xeb,0x00};
    if(!SignatureAt(first,a,sizeof(a))||!SignatureAt(second,b,sizeof(b))){Log("mall label patch skipped: pinned initializer signatures differ");return;}
    if(!WritePinned(first,a,fixedA,sizeof(a)))return;
    if(!WritePinned(second,b,fixedB,sizeof(b))){WritePinned(first,fixedA,a,sizeof(a));Log("mall label patch rolled back");return;}
    Log("mall filter labels: index0=all index1=usable index2=profession; native filters retained");
}

#include "QuestClientTrace.h"
#include "SorcererClothingPatch.h"
void* NormalSpellOwner(void* selector){
    // Mir2Attack wrapper has AttackClassX at+8, NOT an actor at+9C.
    // Reuse InitPlayerClassX's exact initialized-Facade main-player getter.
    using Fn=void*(__fastcall*)(void*);
    if(!selector||!Readable(g_base+0x3056fd0,sizeof(void*)))return nullptr;
    return reinterpret_cast<Fn>(g_base+0x10f8d30)(g_base+0x3056fd0);
}
int NormalSpellClass(void* actor){
    using Fn=int(__fastcall*)(void*);
    auto vt=Field<void*>(actor,0);if(!InImage(vt))return -1;
    auto fn=Field<void*>(vt,0xad8);if(!InImage(fn)||!Readable(fn,1))return -1;
    return reinterpret_cast<Fn>(fn)(actor);
}
#include "ChapterRewardPatch.h"
#include "CutsceneProfessionPatch.h"
#include "AutoSkillMountPatch.h"
#include "AutoSkillPriorityPatch.h"
#include "SorcererAutoSkillPatch.h"
#include "ManualPendingPatch.h"
#include "ManualSkillEventPatch.h"
#include "InventoryUiActionPatch.h"
#include "InspectPanelPatch.h"
#include "GoldExchangePatch.h"
#include "WarriorAttackTrace.h"
#include "WarriorPrepareBinding.h"
bool AutomaticProducerActive(){return g_nativeAutomaticDepth!=0;}
bool PendingBlocksAutomatic(){return g_pendingManualCount&&g_pendingAutomaticOffered&&!g_priorityAdmission&&!g_priorityReplay;}
void PreparePendingEvent(){ResolveManualSkillEvent();g_priorityAdmissionTrace=WarriorTraceState;WarriorTraceFrame();}
void* LearnedNormalSpell(int spell){
    using ManagerFn=void*(__fastcall*)();using FindSpellFn=void*(__fastcall*)(void*,int);
    auto manager=reinterpret_cast<ManagerFn>(g_base+0xba0240)();
    if(!manager||!Readable(manager,sizeof(void*)))return nullptr;
    return reinterpret_cast<FindSpellFn>(g_base+0x111e970)(manager,spell);
}
void* LearnedSorcererPrimaryRuntime(){
    auto desire=Field<void*>(g_base,0x253e790);
    for(int id : {3201,3217,3200})if(auto ability=LearnedNormalSpell(id)){if(ability==desire)return ability;}
    for(int id : {3201,3217,3200})if(auto ability=LearnedNormalSpell(id))return ability;
    return nullptr;
}
bool NormalSpellUsable(void* ability,void* actor){
    using Fn=int(__fastcall*)(void*,void*);
    auto vt=Field<void*>(ability,0);if(!InImage(vt))return false;
    auto fn=Field<void*>(vt,0x368);if(!InImage(fn)||!Readable(fn,1))return false;
    return reinterpret_cast<Fn>(fn)(ability,actor)!=0;
}
void TraceSorcererAutomatic(void* self,int result,bool blocked){
    static unsigned long long previous=0;static unsigned budget=0;
    const auto now=GetTickCount64();if(now-previous<2000||budget>=120)return;
    __try{
        auto owner=NormalSpellOwner(self);if(!owner||NormalSpellClass(owner)!=6)return;
        previous=now;++budget;auto guard=ReadAutoSkillGuard();
        auto context=Field<void*>(self,8);auto ability=LearnedNormalSpell(3213);
        unsigned seen=0,enabled=0;const int count=Field<int>(g_base,0x253e920);
        auto pairs=Field<unsigned char*>(g_base,0x253e918);
        if(count>=0&&count<=256&&Readable(pairs,std::size_t(count)*28))for(int i=0;i<count;++i){
            auto entry=pairs+i*28;auto key=Field<wchar_t*>(entry,0);auto length=Field<int>(entry,8);
            if(length<11||length>64||!Readable(key,std::size_t(length)*2)||wcsncmp(key,L"sorcerer_",9))continue;
            auto index=key[9]-L'0';if(index<0||index>8||key[10])continue;
            seen|=1u<<index;if(Field<int>(entry,16))enabled|=1u<<index;
        }
        auto data=Field<void*>(g_base,0x322fcf0);auto vt=Field<void*>(data,0);auto getter=InImage(vt)?Field<void*>(vt,0x298):nullptr;
        char line[600]{};sprintf_s(line,"sorcerer auto state result=%d blocked=%d role=%u context=%d ownerMatch=%d readable=%d mounted=%d actions=%d critical=%d moving=%d autoCD=%g pending=%d learned3213=%d abilityCD=%g mapCount=%d seen=%X enabled=%X configGetter=%llX",
            result,blocked?1:0,Field<unsigned>(owner,0xa80),context?1:0,context&&Field<void*>(context,0x9c)==owner?1:0,
            guard.readable?1:0,guard.mounted?1:0,guard.queuedActions,guard.cannotInterrupt,Field<int>(g_base,0x253e618),Field<float>(g_base,0x253e7e0),
            g_autoPendingWait&&g_autoPendingWait()?1:0,ability?1:0,ability?Field<float>(ability,0x3d4):0,count,seen,enabled,
            InImage(getter)?static_cast<unsigned long long>(static_cast<unsigned char*>(getter)-g_base):0);Log(line);
    }__except(EXCEPTION_EXECUTE_HANDLER){Log("sorcerer auto state unavailable: guarded read failed");}
}
void TraceSorcererAutomaticUse(void* context,void* config,int result){
    static unsigned budget=0;if(budget>=64)return;
    __try{
        auto owner=NormalSpellOwner(g_base+0x308c950);if(!owner||NormalSpellClass(owner)!=6)return;
        auto spell=Field<int>(config,4);if(spell<3200||spell>=3300)return;
        ++budget;auto ability=LearnedNormalSpell(spell);char line[220]{};
        sprintf_s(line,"sorcerer auto use spell=%d result=%d flag=%u learned=%d castType=%u ownerMatch=%d",
            spell,result,unsigned(Field<unsigned char>(config,0x10)),ability?1:0,ability?unsigned(Field<unsigned char>(ability,0xb6)):0,
            Field<void*>(context,0x9c)==owner?1:0);Log(line);
    }__except(EXCEPTION_EXECUTE_HANDLER){Log("sorcerer auto use trace unavailable: guarded read failed");}
}
using TargetUpdateFn=void(__fastcall*)(void*,float);
TargetUpdateFn g_normalTargetUpdate{};
bool NormalTargetDead(void* actor){
    if(!actor)return false;auto iface=static_cast<unsigned char*>(actor)+0x568;
    auto vt=Field<void*>(iface,0);auto fn=InImage(vt)?Field<void*>(vt,0x10):nullptr;
    using Fn=int(__fastcall*)(void*);return InImage(fn)&&reinterpret_cast<Fn>(fn)(iface)!=0;
}
bool NormalPhysicalShift(){using Fn=short(__fastcall*)(int);return (static_cast<unsigned short>(reinterpret_cast<Fn>(g_base+0x10f6af0)(0x10))&0x8000)!=0;}
int NormalActorType(void* actor){
    if(!actor)return -1;auto iface=static_cast<unsigned char*>(actor)+0x578;auto vt=Field<void*>(iface,0);auto fn=InImage(vt)?Field<void*>(vt,0x10):nullptr;
    using Fn=unsigned char(__fastcall*)(void*);return InImage(fn)?reinterpret_cast<Fn>(fn)(iface):-1;
}
bool NormalAttackable(void* owner,void* target){
    if(!owner||!target)return false;using Getter=void*(__fastcall*)();using Fn=int(__fastcall*)(void*,void*,void*);
    auto manager=reinterpret_cast<Getter>(g_base+0xba0240)();return manager&&reinterpret_cast<Fn>(g_base+0x111fee0)(manager,owner,target)!=0;
}
bool NormalTargetLive(void* actor){
    if(!actor)return false;auto id=Field<unsigned>(actor,0xa80);using Fn=void*(__fastcall*)(void*,unsigned);
    return id&&reinterpret_cast<Fn>(g_base+0x11060f0)(g_base+0x3056fd0,id)==actor;
}
bool ServerManagedTaoistAssist(int id){
    switch(id){case 3002:case 3003:case 3004:case 3006:case 3007:case 3008:case 3015:case 3019:case 3024:case 3025:case 3027:return true;default:return false;}
}
bool ServerManagedRogueAssist(int id){return id==1533||id==1541||id==1549||id==1542||id==1546||id==1548;}
void* ArcherCurrentAttackTarget(){
    auto owner=NormalSpellOwner(g_base+0x308c950);if(!owner||NormalSpellClass(owner)!=3)return nullptr;
    auto target=Field<void*>(g_base,0x253e6dc);auto desire=Field<void*>(g_base,0x253e790);
    const int id=desire?PriorityAbilityID(desire):0;
    const bool attacking=id==2040||id==2041||id==2045||id==2046||id==2047||id==2048||id==2050||id==2053||id==2054||id==2055||id==2056||id==2059;
    if(!attacking||!target||target==owner||!NormalTargetLive(target)||NormalTargetDead(target))return nullptr;
    const int type=NormalActorType(target);if(type!=3&&type!=5&&type!=6)return nullptr;
    return NormalAttackable(owner,target)?target:nullptr;
}
bool ArcherAutoUseAdmission(void* context,void* config){
    __try{
        const int id=Field<int>(config,4);
        auto owner=NormalSpellOwner(g_base+0x308c950);
        if(owner&&NormalSpellClass(owner)==4&&(id==0||ServerManagedTaoistAssist(id)))return false;
        if(owner&&NormalSpellClass(owner)==2&&ServerManagedRogueAssist(id))return false;
        if(id!=2044||!owner||NormalSpellClass(owner)!=3)return true;
        return Field<void*>(context,0x9c)==owner&&ArcherCurrentAttackTarget()!=nullptr;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool ArcherAutomaticTarget(void* ability,void*& target){
    __try{const int id=PriorityAbilityID(ability);
        auto owner=NormalSpellOwner(g_base+0x308c950);
        if(owner&&NormalSpellClass(owner)==4&&ServerManagedTaoistAssist(id))return false;
        if(owner&&NormalSpellClass(owner)==2&&ServerManagedRogueAssist(id))return false;
        if(id!=2044||!owner||NormalSpellClass(owner)!=3)return true;
        target=ArcherCurrentAttackTarget();return target!=nullptr;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void CancelOwnedNormalNative(bool ordinaryBlank,bool invalidTarget){
    auto owner=NormalSpellOwner(g_base+0x308c950);if(!owner||(NormalSpellClass(owner)!=6&&NormalSpellClass(owner)!=4))return;
    auto learned=NormalSpellClass(owner)==4?LearnedNormalSpell(3000):LearnedSorcererPrimaryRuntime();auto desire=Field<void*>(g_base,0x253e790);
    if(!ws::visual::CancelOwnedNormal(true,learned&&learned==desire,ordinaryBlank,invalidTarget))return;
    using GetFn=unsigned char*(__fastcall*)();using SetFn=void(__fastcall*)(void*,void*,int);using ClearFn=void(__fastcall*)(void*,void*);
    auto io=reinterpret_cast<GetFn>(g_base+0xba6cc0)();if(!io)return;
    // The native PressAbilityKey call at11ABC9D uses getter()+9 for Target.
    reinterpret_cast<SetFn>(g_base+0x11be4a0)(io+9,nullptr,0);
    reinterpret_cast<ClearFn>(g_base+0x11be830)(io+9,learned);
    g_normalRelease={};
    static LONG budget=16;if(InterlockedDecrement(&budget)>=0)Log(ordinaryBlank?"normal native cancel: ordinary blank; cleared owned learned normal target/ability":"normal native cancel: dead/removed target; cleared owned learned normal target/ability");
}
void __fastcall NormalTargetUpdateHook(void* self,float delta){
    __try{auto target=Field<void*>(g_base,0x253e6dc);
        auto owner=target?NormalSpellOwner(g_base+0x308c950):nullptr;
        auto learned=owner?(NormalSpellClass(owner)==4?LearnedNormalSpell(3000):(NormalSpellClass(owner)==6?LearnedSorcererPrimaryRuntime():nullptr)):nullptr;
        if(target&&learned&&Field<void*>(g_base,0x253e790)==learned){const bool live=NormalTargetLive(target);const bool dead=live&&NormalTargetDead(target);
            if(!live||dead)CancelOwnedNormalNative(false,true);
            static LONG budget=12;if((!live||dead)&&InterlockedDecrement(&budget)>=0){char line[140]{};sprintf_s(line,"normal target update read-only live=%d dead=%d remainingTarget=%d",live?1:0,dead?1:0,Field<void*>(g_base,0x253e6dc)?1:0);Log(line);}}
    }__except(EXCEPTION_EXECUTE_HANDLER){}
    g_normalTargetUpdate(self,delta);
}
int __fastcall PrimaryClassifyHook(void* self,int spell){
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
    const int original=g_primaryClassify(self,spell);if(original||(spell!=3000&&spell!=3200&&spell!=3201&&spell!=3217))return original;
    __try{
        const bool paired=g_mouseCommand==1&&g_mouseController&&g_normalRelease.controller==g_mouseController&&g_normalRelease.ability;
        if(!paired)return original;
        auto owner=NormalSpellOwner(self);const bool class6=owner&&owner==g_normalRelease.owner&&((NormalSpellClass(owner)==4&&spell==3000)||(NormalSpellClass(owner)==6&&spell!=3000));
        auto learned=class6?LearnedNormalSpell(spell):nullptr;const bool same=learned&&learned==g_normalRelease.ability;
        const auto flags=same?Field<unsigned>(learned,0x3d0):0;
        auto target=Field<void*>(g_base,0x253e6dc);const auto id=target?Field<unsigned>(target,0xa80):0u;
        using Lookup=void*(__fastcall*)(void*,unsigned);
        const bool live=target&&id&&reinterpret_cast<Lookup>(g_base+0x11060f0)(g_base+0x3056fd0,id)==target&&!NormalTargetDead(target);
        const auto image=reinterpret_cast<std::uintptr_t>(g_base);const auto rva=caller>=image?caller-image:0;
        const bool keep=ws::visual::KeepTargetedNormalOnRelease(false,spell,paired,class6,same,live,flags,rva);
        static LONG budget=12;if(InterlockedDecrement(&budget)>=0){char line[240]{};sprintf_s(line,"normal release classify read-only caller=%llX target=%08X live=%d flags=%08X cancelBit8=%d class6=%d sameLearned=%d keepNativeTarget=%d",static_cast<unsigned long long>(rva),id,live?1:0,flags,(flags&8)?1:0,class6?1:0,same?1:0,keep?1:0);Log(line);}
        return keep?1:original;
    }__except(EXCEPTION_EXECUTE_HANDLER){return original;}
}
void* __fastcall NormalSpellHook(void* self){
    const auto returnAddress=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
    // Original always runs first; preserve every non-null result without lookup.
    auto original=g_normalSpell(self);WarriorTraceSelection(original);if(original)return original;
    const auto imageBase=reinterpret_cast<std::uintptr_t>(g_base);
    if(returnAddress<imageBase||!ws::visual::AllowNormalSpellFallback(g_mouseCommand>=0,returnAddress-imageBase)){
        // Forget an old pairing when normal engine queries observe a new/missing
        // main player. Never dereference the saved owner/ability during teardown.
        if(g_normalRelease.owner){__try{if(NormalSpellOwner(self)!=g_normalRelease.owner)g_normalRelease={};}
            __except(EXCEPTION_EXECUTE_HANDLER){g_normalRelease={};}}
        return original;
    }
    __try{
        static const ws::visual::NormalSpellAccess access{NormalSpellOwner,NormalSpellClass,LearnedNormalSpell,NormalSpellUsable};
        if(g_mouseCommand==0){
            // This is the CURRENT command's R8 argument at 11A6170, not the old
            // FSM AttackMMOActor. A blank click must remain a native move/cancel.
            auto trace=Field<void*>(g_mouseController,0x914);
            using CastFn=void*(__fastcall*)(void*);using LookupFn=void*(__fastcall*)(void*,unsigned);
            auto actor=trace?reinterpret_cast<CastFn>(g_base+0xba0440)(trace):nullptr;
            const auto id=actor?Field<unsigned>(actor,0xa80):0u;
            const bool live=actor&&id&&reinterpret_cast<LookupFn>(g_base+0x11060f0)(g_base+0x3056fd0,id)==actor;
            auto owner=NormalSpellOwner(self);
            const bool shift=NormalPhysicalShift();
            const bool immuneShift=Field<int>(g_base,0x32b0254)!=0;
            const int actorType=NormalActorType(actor);
            const bool attackable=live&&NormalAttackable(owner,actor);
            const bool allow=ws::visual::AllowNormalPress(shift,immuneShift,g_mouseController!=nullptr,trace!=nullptr,actor!=nullptr,live&&!NormalTargetDead(actor),owner==actor,actorType,attackable);
            static LONG budget=20;if(InterlockedDecrement(&budget)>=0){char line[230]{};sprintf_s(line,"normal press target read-only shift=%d immuneShift=%d type=%d attackable=%d trace=%d cast=%d target=%08X live=%d self=%d allow=%d",shift?1:0,immuneShift?1:0,actorType,attackable?1:0,trace?1:0,actor?1:0,id,live?1:0,owner==actor?1:0,allow?1:0);Log(line);}
            if(!allow){g_normalRelease={};CancelOwnedNormalNative(true,false);return original;}
        }
        auto resolved=ws::visual::ResolveSorcererNormalInput(original,self,access,g_mouseController,g_mouseCommand!=0,g_normalRelease,NormalPhysicalShift());
        if(resolved){static LONG budget=12;if(InterlockedDecrement(&budget)>=0)Log(g_mouseCommand==0?
            "normal input press: learned class normal selected with native usability check":
            "normal input release: matched prior press ability returned for native cancellation; no cast authorization");}
        return resolved;
    }__except(EXCEPTION_EXECUTE_HANDLER){static LONG budget=4;if(InterlockedDecrement(&budget)>=0)Log("normal spell fallback unavailable during actor transition");return original;}
}
void __fastcall LeftMouseHook(void* self,int release){
    __try{
        static LONG diagnostic=1;
        if(InterlockedExchange(&diagnostic,0)==1){auto vt=Field<void*>(self,0);auto press=InImage(vt)?Field<void*>(vt,0xb90):nullptr;
            char line[160]{};sprintf_s(line,"normal input observer: controllerVTableInImage=%d PressAbilityB90Rva=%llX",InImage(vt)?1:0,
                InImage(press)?static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(press)-reinterpret_cast<std::uintptr_t>(g_base)):0ull);Log(line);}
    }__except(EXCEPTION_EXECUTE_HANDLER){Log("normal input observer: controller vtable unavailable during transition");}
    const int previous=g_mouseCommand;auto previousController=g_mouseController;
    g_mouseCommand=release==0?0:1;g_mouseController=self;
    // Preserve the engine's command and release paths. Never synthesize key
    // state, target, queued action, or OS-level Shift state.
    __try{g_leftMouse(self,release);}
    __finally{if(release!=0)g_normalRelease={};g_mouseCommand=previous;g_mouseController=previousController;}
}
using PacketDiagnosticFn=void(__fastcall*)(void*,const void*,unsigned);
void* SceneActorForDiagnostic(unsigned id);
PacketDiagnosticFn g_runDiagnostic{},g_npcDiagnostic{};
using ReceiveDiagnosticFn=void(__fastcall*)(void*,void*,const void*,unsigned);
ReceiveDiagnosticFn g_receiveDiagnostic{};
void __fastcall ReceiveDiagnostic(void* self,void* socket,const void* packet,unsigned size){
    if(GoldReceiveEncrypted(self,packet,size))return;
    static LONG remaining=256;
    __try {
        const auto id=Field<unsigned short>(packet,0);
        if(id!=1001&&id!=1002&&id!=1004&&InterlockedDecrement(&remaining)>=0){
            char text[224]{};
            sprintf_s(text,"receive read-only id=%u size=%u advertised47=%d advertised65=%d key=%u",
                unsigned(id),size,Field<int>(g_base,0x2539590+47*4),Field<int>(g_base,0x2539590+65*4),unsigned(Field<unsigned char>(self,0x202)));
            Log(text);
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){Log("receive diagnostic unavailable during transition");}
    WarriorTracePacket("receive-before",packet,size);
    const auto inventoryPreviousPacket=g_inventoryDispatchPacket;
    g_inventoryDispatchPacket=size>=2?Field<unsigned short>(packet,0):0;
    InventoryUiPacket(packet,size);
    __try{g_receiveDiagnostic(self,socket,packet,size);}
    __finally{g_inventoryDispatchPacket=inventoryPreviousPacket;}
    WarriorTracePacket("receive-after",packet,size);
}
void PacketDiagnostic(bool run,void* self,const void* packet,unsigned size){
    auto original=run?g_runDiagnostic:g_npcDiagnostic;
    static LONG runBudget=12,npcBudget=12;
    const bool record=InterlockedDecrement(run?&runBudget:&npcBudget)>=0;
    unsigned id=0;int before=0;
    __try {if(record&&size>=(run?12u:16u)&&Readable(packet,size)) {
        id=Field<unsigned>(packet,2);before=Field<int>(g_base,0x253e8bc);
        auto actor=SceneActorForDiagnostic(id);
        char text[320]{};
        sprintf_s(text,"packet read-only before id=%u size=%u object=%08X actor=%d type=%u xy=%.2f,%.2f fields=%u,%u,%u fsm=%d",
            run?47u:65u,size,id,actor?1:0,actor?unsigned(Field<unsigned char>(actor,0x5ab)):255u,
            actor?double(Field<float>(actor,0x80)):0.0,actor?double(Field<float>(actor,0x84)):0.0,
            unsigned(Field<unsigned short>(packet,6)),unsigned(Field<unsigned short>(packet,8)),unsigned(Field<unsigned short>(packet,10)),before);
        Log(text);
    }}__except(EXCEPTION_EXECUTE_HANDLER){Log("packet diagnostic unavailable before original handler");}
    original(self,packet,size);
    __try {if(record){char text[160]{};sprintf_s(text,"packet read-only after id=%u object=%08X actor=%d fsm=%d->%d",run?47u:65u,id,SceneActorForDiagnostic(id)?1:0,before,Field<int>(g_base,0x253e8bc));Log(text);}}
    __except(EXCEPTION_EXECUTE_HANDLER){Log("packet diagnostic unavailable after original handler");}
}
void __fastcall RunDiagnostic(void* self,const void* packet,unsigned size){PacketDiagnostic(true,self,packet,size);}
void __fastcall NpcDiagnostic(void* self,const void* packet,unsigned size){PacketDiagnostic(false,self,packet,size);}
void InstallSorcererMpGlobe(){
    if(GetPrivateProfileIntW(L"VisualPatch",L"SorcererMpGlobe",0,g_ini)!=1)return;
    auto site=g_base+ws::visual::kMpClassCheckRva;std::array<std::uint8_t,16> replacement{};
    if(!Readable(site,replacement.size())||!ws::visual::BuildMpClassCheck({site,replacement.size()},replacement)){
        Log("MP globe extension skipped: pinned class-check signature differs or already patched");return;
    }
    DWORD old{};
    if(!VirtualProtect(site+6,1,PAGE_EXECUTE_READWRITE,&old)){Log("MP globe extension unavailable: protection change failed");return;}
    site[6]=replacement[6];DWORD ignored{};VirtualProtect(site+6,1,old,&ignored);FlushInstructionCache(GetCurrentProcess(),site+6,1);
    Log("MP globe class6 now selects the existing MP material; classes0..5 and invalid7+ retain original selection");
}
void* SceneActorForDiagnostic(unsigned id){
    // Actual Shipping FindRole: facade+808 holds a red-black tree whose
    // nodes store roleID@18 and GUObject index@1c. Bound both traversals.
    auto head=Field<void*>(g_base+0x3056fd0,0x808);
    auto node=head?Field<void*>(head,8):nullptr;
    for(unsigned depth=0;node&&node!=head&&depth<64;++depth){
        if(!Readable(node,0x22)||Field<unsigned char>(node,0x21))return nullptr;
        auto key=Field<unsigned>(node,0x18);
        if(key!=id){node=Field<void*>(node,key<id?0x10:0);continue;}
        auto index=Field<int>(node,0x1c);auto total=Field<int>(g_base,0x26a7460);
        auto objects=Field<void*>(g_base,0x26a7458);
        if(!objects||index<0||total<=0||total>10000000||index>=total)return nullptr;
        auto actor=Field<void*>(objects,std::size_t(index)*sizeof(void*));
        return actor&&Readable(actor,0xa84)&&Field<unsigned>(actor,0xa80)==id?actor:nullptr;
    }
    return nullptr;
}

// Bounded, opt-in diagnostics from the pinned client itself. No engine calls
// or game-field writes are made by this worker; external VM_READ is unavailable
// on the user's elevated game process. ActorType and movement-wait offsets are
// corroborated by the actual IsMainPlayer and packet47 handlers.
DWORD WINAPI HudSnapshotWorker(void*){
    unsigned emitted=0;
    unsigned previousRole=0;int previousFsm=-1,previousWait=-1,previousHp=-1,previousMp=-1;
    for(unsigned tick=0;tick<12000&&emitted<40;++tick){
        Sleep(50);
        __try{
            auto controller=Field<void*>(g_base+0x3056fd0,0x7c8);
            auto pawn=controller?Field<void*>(controller,0x248):nullptr;
            auto table=pawn?Field<void**>(pawn,0):nullptr;
            if(!table||!InImage(table)||Field<void*>(table,0xa88)!=g_base+0x1257b20)continue;
            auto id=Field<unsigned>(pawn,0xa80);
            auto attributes=Field<void*>(pawn,0x65c);
            if(!id||id==0xffffffffu||!attributes||!Readable(attributes,0x1bc))continue;
            auto values=Field<void*>(attributes,0x60);auto count=Field<int>(attributes,0x68);
            if(!values||count<=17||count>1024||!Readable(values,18*sizeof(int)))continue;
            int maxMp=-1;
            if(values&&count>17&&count<=1024&&Readable(values,18*sizeof(int)))maxMp=Field<int>(values,17*sizeof(int));
            auto wait=Field<float>(controller,0x974);
            auto fsm=Field<int>(g_base,0x253e8bc);
            auto hp=Field<int>(attributes,0x1ac),mp=Field<int>(attributes,0x1b4);
            const int waitPositive=wait>0.0f?1:0;
            if(id==previousRole&&fsm==previousFsm&&waitPositive==previousWait&&hp==previousHp&&mp==previousMp)continue;
            if(id!=previousRole){
                char routing[320]{};
                auto instance=g_base+0x311f9b4;
                auto runHandler=Field<void*>(instance,0x400+47*8),npcHandler=Field<void*>(instance,0x400+65*8);
                sprintf_s(routing,"routing read-only build=interaction-diag3 option=%d run47=%llX npc65=%llX runEntry=%02X npcEntry=%02X",
                    GetPrivateProfileIntW(L"VisualPatch",L"PacketDiagnostics",0,g_ini),
                    static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(runHandler)-reinterpret_cast<std::uintptr_t>(g_base)),
                    static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(npcHandler)-reinterpret_cast<std::uintptr_t>(g_base)),
                    unsigned(Field<unsigned char>(g_base,0xd3b740)),unsigned(Field<unsigned char>(g_base,0xd78c50)));
                Log(routing);
            }
            previousRole=id;previousFsm=fsm;previousWait=waitPositive;previousHp=hp;previousMp=mp;
            auto mapped=SceneActorForDiagnostic(id);
            char text[448]{};
            sprintf_s(text,"HUD read-only role=%u actorType=%u class=%u hp=%d/%d mp=%d/%d attrs=%d moveWait=%.3f sceneActor=%d samePawn=%d sceneActorType=%u fsmWait=%d fsmDelay=%.3f control=%d",
                id,unsigned(Field<unsigned char>(pawn,0x5ab)),unsigned(Field<unsigned char>(attributes,0x8b)),
                Field<int>(attributes,0x1ac),Field<int>(attributes,0x1b0),Field<int>(attributes,0x1b4),maxMp,count,
                double(wait),mapped?1:0,mapped==pawn?1:0,
                mapped?unsigned(Field<unsigned char>(mapped,0x5ab)):255u,fsm,double(Field<float>(g_base,0x253e8c0)),Field<int>(g_base+0x3056fd0,0x10));
            Log(text);++emitted;
        }__except(EXCEPTION_EXECUTE_HANDLER){Log("HUD read-only snapshot unavailable during object transition");}
    }
    return 0;
}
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
DWORD Install(){
    {char text[120]{};sprintf_s(text,"build=thread-snapshot-fix1 PacketDiagnostics=%d",GetPrivateProfileIntW(L"VisualPatch",L"PacketDiagnostics",0,g_ini));Log(text);}
    const unsigned char attributePrefix[]={0x48,0x89,0x54,0x24,0x10,0x55,0x56,0x57,0x41,0x54};
    const unsigned char attributeContext[]={0x48,0x83,0xfd,0x06,0x0f,0x84,0x9f,0x01,0,0};
    const unsigned char enumPrefix[]={0x48,0x8b,0xc4,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x70};
    const unsigned char handbookPrefix[]={0x48,0x8b,0xc4,0x55,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57};
    const unsigned char handbookContext[]={0x41,0x83,0xfd,0x06,0x0f,0x84,0x3e,0x01,0,0,0x41,0x8d,0x55,0x10,0x48,0x8d};
    const unsigned char handbookBound[]={0x83,0xfe,0x06,0x7c,0xb1};
    const unsigned char countPrefix[]={0x40,0x57,0x48,0x83,0xec,0x60,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff};
    const unsigned char hitFacadePrefix[]={0x40,0x53,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff};
    const unsigned char hitActorLookupPrefix[]={0x48,0x83,0xec,0x28,0xe8,0x17,0xcf,0xff,0xff,0x48,0x8b,0xc8};
    bool inspectPanel=GetPrivateProfileIntW(L"VisualPatch",L"PlayerInspectPanel",0,g_ini)==1;
    if(inspectPanel&&!PrepareInspectPanel())inspectPanel=false;
    bool clothing=GetPrivateProfileIntW(L"VisualPatch",L"SorcererClothing",0,g_ini)==1;
    const unsigned char equipInitPrefix[]={0x48,0x8b,0xc4,0x48,0x89,0x48,0x08,0x55,0x56,0x57,0x41,0x54};
    const unsigned char equipClassBound[]={0x83,0xf8,0x05,0x0f,0x87,0x2a,0x03,0,0};
    const unsigned char equipLoadCall[]={0xe8,0xb0,0x9b,0x37,0xff};
    if(clothing&&(!SignatureAt(0xdaeab0,equipInitPrefix,sizeof(equipInitPrefix))||!SignatureAt(0xdaeb54,equipClassBound,sizeof(equipClassBound))||!SignatureAt(0xdae85b,equipLoadCall,sizeof(equipLoadCall)))){clothing=false;Log("sorcerer clothing rejected: native Init/load signatures differ");}
    if(clothing){g_sorcererEquipInit=reinterpret_cast<SorcererEquipInitFn>(g_base+0xdaeab0);Log("sorcerer clothing authored-field extension enabled");}
    bool cutscene=GetPrivateProfileIntW(L"VisualPatch",L"SorcererCutscenes",0,g_ini)==1;
    if(cutscene&&!PrepareCutsceneProfessionPatch())cutscene=false;
    bool manualPriority=GetPrivateProfileIntW(L"VisualPatch",L"NativeManualSkillPriority",0,g_ini)==1;
    bool autoGuard=manualPriority||GetPrivateProfileIntW(L"VisualPatch",L"NativeAutoSkillGuard",0,g_ini)==1;
    bool sorcererAuto=GetPrivateProfileIntW(L"VisualPatch",L"SorcererAutomaticSkills",0,g_ini)==1;
    if(sorcererAuto&&!PrepareSorcererAutoSkillPatch())sorcererAuto=false;
    g_autoUseAdmission=ArcherAutoUseAdmission;g_priorityAutomaticTarget=ArcherAutomaticTarget;
    bool sorcererAutoTrace=autoGuard||GetPrivateProfileIntW(L"VisualPatch",L"SorcererAutoDiagnostics",0,g_ini)==1;
    if(sorcererAutoTrace){if(GetPrivateProfileIntW(L"VisualPatch",L"SorcererAutoDiagnostics",0,g_ini)==1){g_nativeAutoTrace=TraceSorcererAutomatic;g_sorcererAutoUseTrace=TraceSorcererAutomaticUse;}
        if(!PrepareSorcererAutoUseTrace())sorcererAutoTrace=false;}
    if(autoGuard&&!PrepareAutoSkillMountPatch())autoGuard=false;
    if(manualPriority&&(!autoGuard||!PrepareAutoSkillPriorityPatch()||!PrepareManualPendingPatch()||!PrepareManualSkillEventPatch())){
        manualPriority=false;Log("manual priority rejected: pinned hook signatures differ");
    }
    bool chapter=GetPrivateProfileIntW(L"VisualPatch",L"SorcererChapterRewards",0,g_ini)==1;
    if(chapter&&!ChapterRewardSignatures()){chapter=false;Log("chapter reward rejected: pinned signatures differ");}
    if(chapter)g_chapterReputation=reinterpret_cast<ChapterReputationFn>(g_base+0x10f8a70);
    bool questTrace=GetPrivateProfileIntW(L"VisualPatch",L"Quest1443Trace",0,g_ini)==1;
    const unsigned char questEventPrefix[]={0x45,0x85,0xc0,0x0f,0x84,0x10,0x06,0,0};
    const unsigned char questSetPrefix[]={0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x83,0xc1,0x10};
    const unsigned char questUploadPrefix[]={0x41,0x3b,0xd0,0x0f,0x8d,0xcf,0,0,0};
    if(questTrace&&(!SignatureAt(0xce6830,questEventPrefix,sizeof(questEventPrefix))||!SignatureAt(0xc36450,questSetPrefix,sizeof(questSetPrefix))||!SignatureAt(0xd7f260,questUploadPrefix,sizeof(questUploadPrefix)))){questTrace=false;Log("quest1443 trace rejected: pinned event/set/upload signature differs");}
    if(questTrace){g_questClientEvent=reinterpret_cast<QuestClientEventFn>(g_base+0xce6830);g_questClientSet=reinterpret_cast<QuestClientSetFn>(g_base+0xc36450);g_questClientUpload=reinterpret_cast<QuestClientUploadFn>(g_base+0xd7f260);Log("quest1443 read-only trace enabled");}
    bool attribute=GetPrivateProfileIntW(L"VisualPatch",L"SorcererAttributePanel",0,g_ini)==1;
    bool bodyFeedback=GetPrivateProfileIntW(L"VisualPatch",L"SorcererHitFeedback",1,g_ini)==1;
    bool hit=GetPrivateProfileIntW(L"VisualPatch",L"HitDiagnostics",0,g_ini)==1||bodyFeedback;
    bool handbook=GetPrivateProfileIntW(L"VisualPatch",L"SorcererHandbook",0,g_ini)==1;
    bool handbookTrace=GetPrivateProfileIntW(L"VisualPatch",L"HandbookTrace",0,g_ini)==1;
    const unsigned char traceDispatch[]={0x48,0x8b,0xc4,0x55,0x41,0x55,0x41,0x56,0x48,0x8d,0xa8,0x58,0xff,0xff,0xff};
    const unsigned char traceSelect[]={0x40,0x57,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff};
    const unsigned char traceList[]={0x44,0x89,0x44,0x24,0x18,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57};
    const unsigned char traceInfo[]={0x41,0x54,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff};
    if(handbookTrace&&(!SignatureAt(0xf0c160,traceDispatch,sizeof(traceDispatch))||!SignatureAt(0xf01de0,traceSelect,sizeof(traceSelect))||!SignatureAt(0xf09080,traceList,sizeof(traceList))||!SignatureAt(0xf0bf30,traceInfo,sizeof(traceInfo)))){handbookTrace=false;Log("handbook trace rejected: pinned dispatch signatures differ");}
    if(handbookTrace){g_handbookDispatch=reinterpret_cast<HandbookUpdateFn>(g_base+0xf0c160);g_handbookSelect=reinterpret_cast<HandbookSelectFn>(g_base+0xf01de0);g_handbookList=reinterpret_cast<HandbookListFn>(g_base+0xf09080);g_handbookInfo=reinterpret_cast<HandbookInfoFn>(g_base+0xf0bf30);}
    if(attribute&&(!SignatureAt(0xdd9d50,attributePrefix,sizeof(attributePrefix))||!SignatureAt(0xdd9300,attributeContext,sizeof(attributeContext)))){attribute=false;Log("attribute candidate rejected: pinned function/context differs");}
    if(attribute){g_attributeRepair=true;g_attributeValue=reinterpret_cast<ws::attribute_panel::GetValueFn>(g_base+ws::attribute_panel::GetValueRva);}
    if(hit&&(!SignatureAt(ws::hit_diag::Handler97Rva,ws::hit_diag::HandlerProlog,sizeof(ws::hit_diag::HandlerProlog))||!SignatureAt(ws::hit_diag::LookupRva,ws::hit_diag::LookupProlog,sizeof(ws::hit_diag::LookupProlog))||!SignatureAt(ws::hit_diag::PushEffectRva,ws::hit_diag::PushProlog,sizeof(ws::hit_diag::PushProlog)))){hit=false;Log("hit diagnostics rejected: pinned function differs");}
    if(hit&&(!SignatureAt(ws::hit_diag::FacadeGetterRva,hitFacadePrefix,sizeof(hitFacadePrefix))||!SignatureAt(ws::hit_diag::ActorLookupRva,hitActorLookupPrefix,sizeof(hitActorLookupPrefix)))){hit=false;Log("hit diagnostics rejected: pinned facade/actor lookup differs");}
    if(hit){g_hit97=reinterpret_cast<ws::hit_diag::HandlerFn>(g_base+ws::hit_diag::Handler97Rva);g_hitLookup=reinterpret_cast<ws::hit_diag::LookupFn>(g_base+ws::hit_diag::LookupRva);g_hitPush=reinterpret_cast<ws::hit_diag::PushFn>(g_base+ws::hit_diag::PushEffectRva);}
    const unsigned char normalTemplateCall[]={0xe8,0x1d,0x24,0x55,0x00},criticalTemplateCall[]={0xe8,0xc9,0x23,0x55,0x00};
    bodyFeedback=bodyFeedback&&hit&&SignatureAt(ws::sorcerer_hit::TemplateLookupRva,ws::sorcerer_hit::TemplatePrefix,sizeof(ws::sorcerer_hit::TemplatePrefix))&&SignatureAt(0xbb261e,normalTemplateCall,sizeof(normalTemplateCall))&&SignatureAt(0xbb2672,criticalTemplateCall,sizeof(criticalTemplateCall));
    if(bodyFeedback)g_hitTemplate=reinterpret_cast<HitTemplateFn>(g_base+ws::sorcerer_hit::TemplateLookupRva);
    if(handbook&&(!SignatureAt(0x1119be0,enumPrefix,sizeof(enumPrefix))||!SignatureAt(0xf02570,handbookPrefix,sizeof(handbookPrefix))||!SignatureAt(0xf02d10,handbookContext,sizeof(handbookContext))||!SignatureAt(0xf0c11a,handbookBound,sizeof(handbookBound))||!SignatureAt(0xc9d800,countPrefix,sizeof(countPrefix)))){handbook=false;Log("handbook candidate rejected: pinned parser/update/count or branch context differs");}
    if(handbook){g_handbookEnum=reinterpret_cast<ws_handbook::EnumLookupFn>(g_base+0x1119be0);g_handbookUpdate=reinterpret_cast<HandbookUpdateFn>(g_base+0xf02570);}
    bool normalSpell=GetPrivateProfileIntW(L"VisualPatch",L"SorcererNormalAttack",0,g_ini)==1;
    if(normalSpell){
        for(const auto& sig:ws::visual::kNormalSpellSignatures)if(!Readable(g_base+sig.rva,sig.size)||memcmp(g_base+sig.rva,sig.bytes,sig.size)){
            normalSpell=false;Log("normal spell hook rejected: pinned signature differs or existing hook owns target");break;
        }
        if(normalSpell){g_normalSpell=reinterpret_cast<NormalSpellFn>(g_base+0x11c2810);g_leftMouse=reinterpret_cast<LeftMouseFn>(g_base+0x11a5f40);g_primaryClassify=reinterpret_cast<PrimaryClassifyFn>(g_base+0x11c0c60);g_normalTargetUpdate=reinterpret_cast<TargetUpdateFn>(g_base+0x11c0560);}
    }
    auto page=static_cast<unsigned char*>(NearPage(reinterpret_cast<std::uintptr_t>(g_base+0xf844bd)));if(!page)return ERROR_NOT_ENOUGH_MEMORY;
    const wchar_t sorcerer[]=L"SO-";memcpy(page+128,sorcerer,sizeof(sorcerer));std::array<std::uint8_t,34> code{};
    if(!ws::visual::BuildPrefixThunk(code,reinterpret_cast<std::uintptr_t>(page),reinterpret_cast<std::uintptr_t>(g_base+0xf844c4),reinterpret_cast<std::uintptr_t>(g_base+0x1e81140),reinterpret_cast<std::uintptr_t>(page+128))){VirtualFree(page,0,MEM_RELEASE);return ERROR_INVALID_ADDRESS;}
    memcpy(page,code.data(),code.size());DWORD protection{};if(!VirtualProtect(page,4096,PAGE_EXECUTE_READ,&protection)){auto err=GetLastError();VirtualFree(page,0,MEM_RELEASE);return err;}FlushInstructionCache(GetCurrentProcess(),page,4096);
    g_create=reinterpret_cast<CreateFn>(g_base+0xf84450);g_enter=reinterpret_cast<EnterFn>(g_base+0x12db880);g_select=reinterpret_cast<SelectFn>(g_base+0x12db4c0);g_prefixOriginal=g_base+0xf844bd;
    g_find=reinterpret_cast<FindFn>(g_base+0x112710);g_refresh=reinterpret_cast<RefreshFn>(g_base+0x12628e0);g_preview=reinterpret_cast<PreviewFn>(g_base+0x10f8cf0);
    LONG error=DetourTransactionBegin();if(error){VirtualFree(page,0,MEM_RELEASE);return error;}
    std::vector<HANDLE> handles;HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
    if(snapshot==INVALID_HANDLE_VALUE)error=GetLastError();else{THREADENTRY32 entry{sizeof(entry)};
        if(Thread32First(snapshot,&entry))do{if(entry.th32OwnerProcessID!=GetCurrentProcessId()||entry.th32ThreadID==GetCurrentThreadId())continue;
            HANDLE h=OpenLivePatchThread(entry.th32ThreadID,error);
            if(!h){if(error){char line[140]{};sprintf_s(line,"thread enrollment failed: stage=open tid=%lu error=%ld",entry.th32ThreadID,error);Log(line);break;}continue;}
            handles.push_back(h);error=DetourUpdateThread(h);
            if(error){char line[140]{};sprintf_s(line,"thread enrollment failed: stage=update tid=%lu error=%ld",entry.th32ThreadID,error);Log(line);break;}
        }while(Thread32Next(snapshot,&entry));CloseHandle(snapshot);}
    if(!error)error=DetourUpdateThread(GetCurrentThread());
    if(!error)error=DetourAttach(reinterpret_cast<PVOID*>(&g_create),reinterpret_cast<PVOID>(CreateHook));
    if(!error)error=DetourAttach(reinterpret_cast<PVOID*>(&g_enter),reinterpret_cast<PVOID>(EnterHook));
    // SelectPreview deliberately remains owned by existing dll1.dll; never overwrite or chain it.
    // Interior LEA is a complete seven-byte instruction. Detours owns its relocation/rollback in the same transaction.
    if(!error)error=DetourAttach(&g_prefixOriginal,page);
    if(!error&&PrepareGoldExchangePatch())error=AttachGoldExchangePatch();
    if(!error&&inspectPanel)error=AttachInspectPanel();
    if(!error&&chapter)error=DetourAttach(reinterpret_cast<PVOID*>(&g_chapterReputation),reinterpret_cast<PVOID>(ChapterReputationHook));
    if(!error&&cutscene)error=AttachCutsceneProfessionPatch();
    if(!error&&autoGuard)error=AttachAutoSkillMountPatch();
    if(!error&&sorcererAuto)error=AttachSorcererAutoSkillPatch();
    if(!error&&sorcererAutoTrace)error=AttachSorcererAutoUseTrace();
    if(!error&&manualPriority)error=AttachAutoSkillPriorityPatch();
    if(!error&&manualPriority)error=AttachManualPendingPatch();
    if(!error&&GetPrivateProfileIntW(L"VisualPatch",L"InventoryUiActionGuard",1,g_ini)!=0&&PrepareInventoryUiActionPatch())
        error=AttachInventoryUiActionPatch();
    if(!error&&manualPriority)error=AttachManualSkillEventPatch();
    if(!error&&clothing)error=DetourAttach(reinterpret_cast<PVOID*>(&g_sorcererEquipInit),reinterpret_cast<PVOID>(SorcererEquipInitHook));
    if(!error&&questTrace)error=DetourAttach(reinterpret_cast<PVOID*>(&g_questClientEvent),reinterpret_cast<PVOID>(QuestClientEventHook));
    if(!error&&questTrace)error=DetourAttach(reinterpret_cast<PVOID*>(&g_questClientSet),reinterpret_cast<PVOID>(QuestClientSetHook));
    if(!error&&questTrace)error=DetourAttach(reinterpret_cast<PVOID*>(&g_questClientUpload),reinterpret_cast<PVOID>(QuestClientUploadHook));
    if(!error&&normalSpell)error=DetourAttach(reinterpret_cast<PVOID*>(&g_normalSpell),reinterpret_cast<PVOID>(NormalSpellHook));
    if(!error&&normalSpell)error=DetourAttach(reinterpret_cast<PVOID*>(&g_leftMouse),reinterpret_cast<PVOID>(LeftMouseHook));
    if(!error&&normalSpell)error=DetourAttach(reinterpret_cast<PVOID*>(&g_primaryClassify),reinterpret_cast<PVOID>(PrimaryClassifyHook));
    if(!error&&normalSpell)error=DetourAttach(reinterpret_cast<PVOID*>(&g_normalTargetUpdate),reinterpret_cast<PVOID>(NormalTargetUpdateHook));
    if(!error&&attribute)error=DetourAttach(reinterpret_cast<PVOID*>(&g_attributeValue),reinterpret_cast<PVOID>(AttributeValueHook));
    if(!error&&hit)error=DetourAttach(reinterpret_cast<PVOID*>(&g_hit97),reinterpret_cast<PVOID>(Hit97Hook));
    if(!error&&hit)error=DetourAttach(reinterpret_cast<PVOID*>(&g_hitLookup),reinterpret_cast<PVOID>(HitLookupHook));
    if(!error&&hit)error=DetourAttach(reinterpret_cast<PVOID*>(&g_hitPush),reinterpret_cast<PVOID>(HitPushHook));
    if(!error&&bodyFeedback)error=DetourAttach(reinterpret_cast<PVOID*>(&g_hitTemplate),reinterpret_cast<PVOID>(HitTemplateHook));
    if(!error&&handbook)error=DetourAttach(reinterpret_cast<PVOID*>(&g_handbookEnum),reinterpret_cast<PVOID>(HandbookEnumHook));
    if(!error&&handbook)error=DetourAttach(reinterpret_cast<PVOID*>(&g_handbookUpdate),reinterpret_cast<PVOID>(HandbookUpdateHook));
    if(!error&&handbookTrace)error=DetourAttach(reinterpret_cast<PVOID*>(&g_handbookDispatch),reinterpret_cast<PVOID>(HandbookDispatchHook));
    if(!error&&handbookTrace)error=DetourAttach(reinterpret_cast<PVOID*>(&g_handbookSelect),reinterpret_cast<PVOID>(HandbookSelectHook));
    if(!error&&handbookTrace)error=DetourAttach(reinterpret_cast<PVOID*>(&g_handbookList),reinterpret_cast<PVOID>(HandbookListHook));
    if(!error&&handbookTrace)error=DetourAttach(reinterpret_cast<PVOID*>(&g_handbookInfo),reinterpret_cast<PVOID>(HandbookInfoHook));
    if(!error&&GetPrivateProfileIntW(L"VisualPatch",L"WarriorPrepareBinding",1,g_ini)!=0&&PrepareWarriorBinding()){
        error=AttachWarriorBinding();if(!error)Log("warrior prepare binding attached: native clear/recovery preserved; class0 melee only");
    }
    if(!error&&GetPrivateProfileIntW(L"VisualPatch",L"PacketDiagnostics",0,g_ini)==1){
        const unsigned char runPrefix[]={0x48,0x8b,0xc4,0x55,0x41,0x54,0x41,0x55};
        const unsigned char npcPrefix[]={0x40,0x57,0x48,0x83,0xec,0x30,0x48,0xc7};
        if(memcmp(g_base+0xd3b740,runPrefix,sizeof(runPrefix))||memcmp(g_base+0xd78c50,npcPrefix,sizeof(npcPrefix))){
            Log("packet diagnostics skipped: pinned handler signature differs or existing hook owns it");
        }else{
            g_runDiagnostic=reinterpret_cast<PacketDiagnosticFn>(g_base+0xd3b740);
            g_npcDiagnostic=reinterpret_cast<PacketDiagnosticFn>(g_base+0xd78c50);
            error=DetourAttach(reinterpret_cast<PVOID*>(&g_runDiagnostic),reinterpret_cast<PVOID>(RunDiagnostic));
            if(!error)error=DetourAttach(reinterpret_cast<PVOID*>(&g_npcDiagnostic),reinterpret_cast<PVOID>(NpcDiagnostic));
            const unsigned char receivePrefix[]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55};
            if(!error&&!memcmp(g_base+0xd43ff0,receivePrefix,sizeof(receivePrefix))){
                g_receiveDiagnostic=reinterpret_cast<ReceiveDiagnosticFn>(g_base+0xd43ff0);
                error=DetourAttach(reinterpret_cast<PVOID*>(&g_receiveDiagnostic),reinterpret_cast<PVOID>(ReceiveDiagnostic));
            }else if(!error)Log("receive diagnostics skipped: existing hook or differing signature");
        }
    }
    g_warriorTraceEnabled=GetPrivateProfileIntW(L"VisualPatch",L"WarriorAttackTrace",1,g_ini)!=0;
    if(!error&&(g_warriorTraceEnabled||g_inventoryClear||g_goldEvent)&&!g_receiveDiagnostic){
        const unsigned char receivePrefix[]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55};
        if(SignatureAt(0xd43ff0,receivePrefix,sizeof(receivePrefix))){
            g_receiveDiagnostic=reinterpret_cast<ReceiveDiagnosticFn>(g_base+0xd43ff0);
            error=DetourAttach(reinterpret_cast<PVOID*>(&g_receiveDiagnostic),reinterpret_cast<PVOID>(ReceiveDiagnostic));
            Log("warrior-chain read-only admission/selection/combat trace enabled; bounded12000; decrypted combat notifications; no packet writes");
        }else Log("warrior-chain receive trace skipped: signature or existing hook differs");
    }
    if(!error){error=DetourTransactionCommit();if(error){char line[100]{};sprintf_s(line,"hook transaction failed: stage=commit error=%ld",error);Log(line);}}
    else {char line[100]{};sprintf_s(line,"hook transaction aborted: stage=enroll-or-attach error=%ld",error);Log(line);DetourTransactionAbort();}
    for(auto h:handles)CloseHandle(h);
    if(error){VirtualFree(page,0,MEM_RELEASE);return error;}
    if(manualPriority){
        EnableManualPendingBridges();g_priorityAutomaticSource=AutomaticProducerActive;
        g_autoPendingWait=PendingBlocksAutomatic;g_priorityScriptReplay=ReplayManualScriptEvent;
        g_pendingFramePrepare=PreparePendingEvent;
        Log("installed: native/script manual priority and actual OffMount pending replay");
    }
    g_thunk=page;HMODULE pin{};GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<const wchar_t*>(g_self),&pin);
    Log("installed: profession6 preview avatar14/15 + SO scene events + SelectModel idle; no network/global profession writes");
    if(chapter)InstallChapterRewardBounds();
    if(normalSpell)Log("installed: typed class6 input-only normal attack with paired release identity; reset/idle queries unchanged");
    if(attribute){const unsigned char nops[]={0x90,0x90,0x90,0x90,0x90,0x90};
        Log(WritePinned(ws::attribute_panel::SkipClass6BranchRva,ws::attribute_panel::SkipClass6Branch,nops,sizeof(nops))?
            "attribute installed: class6 range init skip removed; exact numeric late schema repair and bounded original-value diagnostics active":
            "attribute range init patch unavailable; guarded numeric late schema repair and diagnostics remain active");}
    if(hit)Log("hit diagnostics installed: bounded97 lookup/effect scalar tracing; no packet or gameplay writes");
    if(bodyFeedback)Log("sorcerer body feedback installed: authored missing-weapon mapping; only first native normal/critical body lookup");
    if(handbook)Log("handbook enum1024 installed; visible category remains gated until real loaded array/count verified");
    InstallSorcererMpGlobe();
    InstallMallFilterLabels();
    if(GetPrivateProfileIntW(L"VisualPatch",L"HudDiagnostics",0,g_ini)==1){
        auto worker=CreateThread(nullptr,0,HudSnapshotWorker,nullptr,0,nullptr);
        if(worker){CloseHandle(worker);Log("HUD read-only diagnostics enabled: at most40 valid in-scene snapshots, auto-stop600 seconds");}
        else Log("HUD read-only diagnostics unavailable: thread creation failed");
    }
    return ERROR_SUCCESS;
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
