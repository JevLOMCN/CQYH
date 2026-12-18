#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <array>
#include <intrin.h>
#include "PreviewThunk.h"
#include "MpGlobePatch.h"
#include "NormalSpellPatch.h"
#include "AttributeRangePolicy.h"
#include "HitDiagnosticContract.h"
#include "SorcererHitPolicy.h"
#include "../WsHandbookUi/HandbookSorcererPolicy.h"

struct NormalMock {
    int cls=6,ownerCalls=0,classCalls=0,learnedCalls=0,usableCalls=0;
    int lastSpell=0;bool hasOwner=true,hasLearned=true,canUse=true;
    void* actor=reinterpret_cast<void*>(0x1000);
    void* ability=reinterpret_cast<void*>(0x2000);
} normalMock;
__declspec(noinline) std::uintptr_t CaptureTailCaller(){return reinterpret_cast<std::uintptr_t>(_ReturnAddress());}
void* MockNormalOwner(void*){++normalMock.ownerCalls;return normalMock.hasOwner?normalMock.actor:nullptr;}
int MockNormalClass(void* actor){++normalMock.classCalls;return actor==normalMock.actor?normalMock.cls:-1;}
void* MockLearnedNormal(int id){++normalMock.learnedCalls;normalMock.lastSpell=id;return normalMock.hasLearned&&id==(normalMock.cls==4?3000:3200)?normalMock.ability:nullptr;}
bool MockNormalUsable(void* ability,void* actor){++normalMock.usableCalls;return ability==normalMock.ability&&actor==normalMock.actor&&normalMock.canUse;}

unsigned checks=0;
void Check(bool value,const char* text){++checks;if(!value){std::printf("FAIL: %s\n",text);ExitProcess(1);}}
int wmain(int argc,wchar_t** argv){
 using ws::sorcerer_hit::Eligible;
 for(unsigned skill : {3200u,3201u,3202u,3209u,3217u,32010u,32170u})
  Check(Eligible(skill,-8,5,13,0,0,6,0xbb2623),"real Sorcerer monster hit may use authored fallback");
 Check(Eligible(32010,-5,6,1,0,0,7,0xbb2677),"critical missing sword mapping");
 Check(!Eligible(1030,-8,5,13,0,0,6,0xbb2623),"other classes untouched");
 Check(!Eligible(32010,-8,2,13,0,0,6,0xbb2623),"player targets untouched");
 Check(!Eligible(32010,0,5,13,0,0,6,0xbb2623),"zero damage untouched");
 Check(!Eligible(32010,8,5,13,0,0,6,0xbb2623),"healing untouched");
 Check(!Eligible(32010,-8,5,13,6,0,6,0xbb2623),"valid body mapping untouched");
 Check(!Eligible(32010,-8,5,13,0,1,6,0xbb2623),"elemental query untouched");
 Check(!Eligible(32010,-8,5,13,0,0,6,0xbb2645),"second elemental query not duplicated");
 Check(!Eligible(32010,-8,5,13,0,0,7,0xbb269a),"critical second lookup untouched");
 Check(!Eligible(32010,-8,5,0,0,0,6,0xbb2623),"unarmed default not replaced");
 ws::sorcerer_hit::Group authored[]={{0,6,0,0},{13,0,0,0}};
 Check(ws::sorcerer_hit::Fallback(authored,2,13).hit==6,"missing staff uses authored unarmed hit");
 ws::sorcerer_hit::Group moved[]={{0,5,0,0},{13,1,0,0},{13,0,0,0}};
 Check(ws::sorcerer_hit::Fallback(moved,3,1).hit==1,"recover sword mapping moved by old resource patch");
 Check(ws::sorcerer_hit::Fallback(moved,3,13).hit==0,"existing staff mapping preserved");
 Check(Eligible(32010,-8,5,13,13,0,6,0xbb2623),"legacy staff pass-through is eligible");
 Check(!Eligible(32010,-8,5,1,13,0,6,0xbb2623),"staff pass-through cannot replace another weapon");
 Check(ws::sorcerer_hit::Resolve(moved,3,13,13).hit==1,"legacy staff branch uses its own authored hit");
 Check(ws::sorcerer_hit::Resolve(moved,3,13,1).hit==0,"already selected authored hit preserved");
 Check(ws::sorcerer_hit::Resolve(moved,3,1,0).hit==1,"missing sword recovery preserved");
 Check(ws::sorcerer_hit::Fallback(nullptr,3,13).hit==0,"missing array refused");
 Check(ws::sorcerer_hit::Fallback(authored,65,13).hit==0,"invalid group count refused");
 for(bool shift:{false,true})for(bool immune:{false,true}){
  Check(ws::visual::AllowNormalPress(shift,immune,true,false,false,false,false,-1,false)==shift,"ground only physical Shift allows cast");
  Check(!ws::visual::AllowNormalPress(shift,immune,true,true,true,true,false,4,false),"friendly functional NPC always stays interactive");
  Check(ws::visual::AllowNormalPress(shift,immune,true,true,true,true,false,4,true),"hostile attackable NPC is not blanket blocked");
  for(int type:{5,6})Check(ws::visual::AllowNormalPress(shift,immune,true,true,true,true,false,type,true),"monster and boss retain ordinary continuous attack");
  Check(ws::visual::AllowNormalPress(shift,immune,true,true,true,true,false,3,true)==(shift||immune),"PK player ordinary click requires immune Shift; physical Shift still forces");
  Check(ws::visual::AllowNormalPress(shift,immune,true,true,true,true,false,3,false)==shift,"friendly player only physical Shift can force");
  for(int type:{3,4,5,6}){
   Check(!ws::visual::AllowNormalPress(shift,immune,true,true,true,false,false,type,true),"dead/removed target cannot cast");
   Check(!ws::visual::AllowNormalPress(shift,immune,true,true,true,true,true,type,true),"self click cannot attack");
   Check(!ws::visual::AllowNormalPress(shift,immune,false,true,true,true,false,type,true),"missing controller cannot cast");
  }
 }
 Check(ws::visual::CancelOwnedNormal(true,true,true,false),"ordinary ground/friendly click cancels owned normal attack");
 for(bool c:{false,true})for(bool s:{false,true})for(bool b:{false,true})for(bool d:{false,true})
   Check(ws::visual::CancelOwnedNormal(c,s,b,d)==(c&&s&&(b||d)),"only own class6 learned3200 cancels on blank/death/removal");
 Check(ws::visual::AllowNormalPressTarget(true,true,true,true,false),"live current monster trace allows native attack processing");
 Check(!ws::visual::AllowNormalPressTarget(true,false,false,false,false),"blank click preserves original null and native movement");
 for(bool oldLock:{false,true}){(void)oldLock;Check(!ws::visual::AllowNormalPressTarget(true,false,false,false,false),"old locked target never authorizes a new blank click");}
 Check(!ws::visual::AllowNormalPressTarget(true,true,true,false,false),"removed scene actor cannot authorize attack");
 Check(!ws::visual::AllowNormalPressTarget(true,true,false,false,false),"non MMO trace stays native");
 Check(!ws::visual::AllowNormalPressTarget(true,true,true,true,true),"own actor cannot authorize normal fallback");
 Check(!ws::visual::AllowNormalPressTarget(false,true,true,true,false),"controller transition rejected");
 for(auto site:{0x11abc8du,0x11abcb7u,0x11abccfu}){
    Check(ws::visual::KeepTargetedNormalOnRelease(false,3200,true,true,true,true,0x50,site),"matched class6 normal release keeps original approved target loop");
    for(unsigned bit=0;bit<5;++bit){bool values[5]={true,true,true,true,true};values[bit]=false;
        Check(!ws::visual::KeepTargetedNormalOnRelease(false,values[0]?3200:1030,values[1],values[2],values[3],values[4],0x50,site),"missing release identity or target prerequisite preserves original cancel");}
    for(unsigned flags:{0u,8u,0x10u,0x40u,0x58u})Check(!ws::visual::KeepTargetedNormalOnRelease(false,3200,true,true,true,true,flags,site),"explicit release cancel or missing caller flags remains cancellable");
 }
 for(auto site:{0u,0x11a60abu,0x11be954u,0x11be9b9u,0x11ae2d7u})Check(!ws::visual::KeepTargetedNormalOnRelease(false,3200,true,true,true,true,0x50,site),"idle reset input query and dynamic calls cannot create repeat intent");
 Check(ws::visual::KeepTargetedNormalOnRelease(true,1030,false,false,false,false,8,0),"original primary recognition of old professions preserved");
 for(int row=0;row<7;++row){
    std::array<std::uint8_t,0x1dc> schema{};const unsigned low[]={6,8,10,12,14,2,4},high[]={7,9,11,13,15,3,5};
    const unsigned arrays[]={0x100,0x120,0x140,0x160,0x180,0x1a0},values[]={low[row],high[row],low[row],high[row],0x38d1b717,0x38d1b717};
    for(auto offset:{0x1c0u,0x1c4u,0x1c8u,0x1ccu}){unsigned one=1;memcpy(schema.data()+offset,&one,4);}
    for(unsigned a=0;a<6;++a)for(unsigned cls=0;cls<6;++cls)memcpy(schema.data()+arrays[a]+cls*4,&values[a],4);
    auto original=schema;Check(ws::attribute_panel::FillMissingClass6Range(schema,0,row,5)==ws::attribute_panel::RangePatchStatus::Rejected,"other class numeric schema remains unchanged");
    Check(schema==original,"schema rejection has no writes");
    Check(ws::attribute_panel::FillMissingClass6Range(schema,0,row,6)==ws::attribute_panel::RangePatchStatus::Applied,"exact class6 range schema repaired after late install");
    for(unsigned i=0;i<schema.size();++i){bool allowed=false;for(auto at:arrays)if(i>=at+24&&i<at+28)allowed=true;if(!allowed)Check(schema[i]==original[i],"range repair never modifies FString or existing classes");}
    Check(ws::attribute_panel::FillMissingClass6Range(schema,0,row,6)==ws::attribute_panel::RangePatchStatus::AlreadyInitialized,"range schema repair idempotent");
    original[0x100]^=1;auto mutated=original;Check(ws::attribute_panel::FillMissingClass6Range(mutated,0,row,6)==ws::attribute_panel::RangePatchStatus::Rejected&&mutated==original,"changed legacy schema fails closed without writes");
 }
 Check(ws::hit_diag::CompoundKey(3200,1,0)==0x0c800100,"hit diagnostic compound key follows actualskill ABI");
 Check(ws::hit_diag::BaseKey(0x0c800102)==0x0c800002,"hit diagnostic basekey preserves rune");
 for(auto name:{L"ht_Rune_Sorcerer",L"htRune_Sorcerer",L"E_ht_Rune_Sorcerer"})Check(ws_handbook::ResolveSorcererRune(L"EHANDBOOK_TYPE",name)==1024,"exact sorcerer codex token uses independent localnamespace");
 Check(!ws_handbook::ResolveSorcererRune(L"OTHER_ENUM",L"ht_Rune_Sorcerer"),"other enum unchanged");
 for(auto name:{L"ht_Rune_Warrior",L"ht_Rune_Mage",L"ht_Rune_Rogue",L"ht_Rune_Archer",L"ht_Rune_Taoist",L"ht_Rune_Spear",L"AirBlue"})Check(!ws_handbook::ResolveSorcererRune(L"EHANDBOOK_TYPE",name),"old six and AirBlue tokens preserved");
 int realTypes[]={16,17,18,19,20,24,1024};
 Check(ws_handbook::ReadyToReveal(realTypes,7,7,48),"seventh codex only reveals actual48rows and exact oldsix plus1024");
 auto reverseIndex=[&](int type,int bound){for(int i=0;i<bound;++i)if(realTypes[i]==type)return i;return 0;};
 for(int i=0;i<6;++i)Check(reverseIndex(realTypes[i],6)==reverseIndex(realTypes[i],7),"reverse dropdown bound preserves original six indices");
 Check(reverseIndex(1024,6)==0&&reverseIndex(1024,7)==6,"reverse dropdown seventh no longer falls back to warrior");
 for(int n:{0,6,8})Check(!ws_handbook::ReadyToReveal(realTypes,n,8,48),"unexpected codex array count rejected");
 for(int rows:{0,47,49})Check(!ws_handbook::ReadyToReveal(realTypes,7,7,rows),"wrong realcodex rowcount stays hidden");
 realTypes[6]=22;Check(!ws_handbook::ReadyToReveal(realTypes,7,7,48),"AirBlue cannot masquerade as Sorcerer");realTypes[6]=1024;
 realTypes[5]=21;Check(!ws_handbook::ReadyToReveal(realTypes,7,7,48),"old spear category never overwritten");
 for(bool press:{false,true})for(std::uintptr_t caller:{0u,0x11a60abu,0x11be954u,0x11be9b9u,0x11ae2d7u})
    Check(ws::visual::AllowNormalSpellFallback(press,caller)==(press&&caller==0x11a60ab),"only actual mouse command callsite admits fallback; idle reset dynamic queries denied");
 // Actual AMD64 mock: command CALLs a wrapper which tail-JMPs the getter.
 // Verify _ReturnAddress is the command's return site, not the tail wrapper.
 auto tailPage=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
 Check(tailPage!=nullptr,"allocate isolated tail-call fixture");
 const unsigned char command[]={0x48,0x83,0xec,0x28,0xe8,0x37,0,0,0,0x48,0x83,0xc4,0x28,0xc3};
 memcpy(tailPage,command,sizeof(command));
 const unsigned char jump[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};
 memcpy(tailPage+0x40,jump,sizeof(jump));auto target=reinterpret_cast<std::uintptr_t>(CaptureTailCaller);memcpy(tailPage+0x42,&target,sizeof(target));
 DWORD tailOld{};Check(VirtualProtect(tailPage,4096,PAGE_EXECUTE_READ,&tailOld)!=0,"tail-call fixture RX");FlushInstructionCache(GetCurrentProcess(),tailPage,4096);
 using TailCaller=std::uintptr_t(*)();Check(reinterpret_cast<TailCaller>(tailPage)()==reinterpret_cast<std::uintptr_t>(tailPage+9),"typed getter return address survives an intervening tail-jump wrapper");
 VirtualFree(tailPage,0,MEM_RELEASE);
 const ws::visual::NormalSpellAccess access{MockNormalOwner,MockNormalClass,MockLearnedNormal,MockNormalUsable};
 {
  auto ranged=access;
  ranged.learned=[](int id)->void*{return reinterpret_cast<void*>(static_cast<std::uintptr_t>(id));};
  ranged.usable=[](void*,void*){return true;};
  normalMock={};
  Check(ws::visual::ResolveSorcererNormalSpell(nullptr,reinterpret_cast<void*>(1),ranged)==reinterpret_cast<void*>(3201),"ordinary click prefers learned Demon Missile");
  Check(ws::visual::ResolveSorcererNormalSpell(nullptr,reinterpret_cast<void*>(1),ranged,true)==reinterpret_cast<void*>(3200),"Shift forces melee even when ranged abilities are learned");
  ws::visual::NormalSpellReleaseState pair{};
  auto controller=reinterpret_cast<void*>(2);
  Check(ws::visual::ResolveSorcererNormalInput(nullptr,reinterpret_cast<void*>(1),ranged,controller,false,pair,true)==reinterpret_cast<void*>(3200),"Shift press pairs melee");
  Check(ws::visual::ResolveSorcererNormalInput(nullptr,reinterpret_cast<void*>(1),ranged,controller,true,pair,false)==reinterpret_cast<void*>(3200),"release keeps press identity after Shift changes");
 }
 void* selector=reinterpret_cast<void*>(0x3000);void* original=reinterpret_cast<void*>(0x4000);
 for(int cls=-1;cls<=9;++cls){normalMock={};normalMock.cls=cls;
    Check(ws::visual::ResolveSorcererNormalSpell(original,selector,access)==original,"normal selector preserves every original non-null result");
    Check(normalMock.ownerCalls==0&&normalMock.classCalls==0&&normalMock.learnedCalls==0&&normalMock.usableCalls==0,"original normal result never performs fallback reads");
 }
 for(int cls=-1;cls<=9;++cls){normalMock={};normalMock.cls=cls;auto result=ws::visual::ResolveSorcererNormalSpell(nullptr,selector,access);
    Check(result==((cls==4||cls==6)?normalMock.ability:nullptr),"only Taoist and Sorcerer receive their learned normal fallback");
    Check(normalMock.learnedCalls==(cls==6?3:(cls==4?1:0))&&normalMock.usableCalls==((cls==4||cls==6)?1:0),"fallback only queries the correct profession skill");
    if(cls==6)Check(normalMock.lastSpell==3200,"fallback looks up exactly learned3200");
    if(cls==4){Check(normalMock.lastSpell==3000,"Taoist selects only learned melee3000");
     ws::visual::NormalSpellReleaseState pair{};auto ctrl=reinterpret_cast<void*>(9);
     Check(ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,ctrl,false,pair)==normalMock.ability,"Taoist press pairs native normal");
     normalMock.canUse=false;Check(ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,ctrl,true,pair)==normalMock.ability,"Taoist release preserves spent-mana cancellation");
     normalMock.canUse=true;normalMock.hasLearned=false;Check(!ws::visual::ResolveSorcererNormalSpell(nullptr,selector,access),"unlearned Taoist melee is unavailable");
     normalMock.hasLearned=true;normalMock.canUse=false;Check(!ws::visual::ResolveSorcererNormalSpell(nullptr,selector,access),"Taoist native usability remains authoritative");
     Check(ws::visual::KeepTargetedNormalOnRelease(false,3000,true,true,true,true,0x50,0x11abc8d),"Taoist matching release retains native target");
    }
 }
 normalMock={};normalMock.hasOwner=false;Check(!ws::visual::ResolveSorcererNormalSpell(nullptr,selector,access)&&normalMock.classCalls==0,"missing owner does not create an actor");
 normalMock={};normalMock.hasLearned=false;Check(!ws::visual::ResolveSorcererNormalSpell(nullptr,selector,access)&&normalMock.usableCalls==0,"unlearned3200 remains unavailable");
 normalMock={};normalMock.canUse=false;Check(!ws::visual::ResolveSorcererNormalSpell(nullptr,selector,access)&&normalMock.usableCalls==1,"native mana/usability rejection preserved");
 normalMock={};Check(!ws::visual::ResolveSorcererNormalSpell(nullptr,nullptr,access)&&normalMock.ownerCalls==0,"missing selector denied");
 Check(!ws::visual::ResolveSorcererNormalSpell(nullptr,selector,{}),"incomplete typed access denied");
 struct MockAttackWrapper{void* vtable;void* attackClassX;} emptyWrapper{nullptr,nullptr};
 normalMock={};Check(ws::visual::ResolveSorcererNormalSpell(nullptr,&emptyWrapper,access)==normalMock.ability,"upper wrapper fallback works without constructing class6 AttackClassX");
 Check(!emptyWrapper.attackClassX&&!emptyWrapper.vtable,"fallback never mutates or impersonates an attack-class object");
 ws::visual::NormalSpellReleaseState armed{};void* controller=reinterpret_cast<void*>(0x5000);
 normalMock={};Check(!ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,true,armed),"release without a matching press never creates intent");
 Check(ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,false,armed)==normalMock.ability,"press arms only the real learned usable normal ability");
 Check(armed.owner==normalMock.actor&&armed.ability==normalMock.ability&&armed.controller==controller,"release identity binds current owner ability and controller");
 normalMock.canUse=false;auto usabilityCalls=normalMock.usableCalls;
 Check(ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,true,armed)==normalMock.ability,"spent mana cannot block matching release cancellation");
 Check(normalMock.usableCalls==usabilityCalls,"release does not reauthorize a new cast");
 Check(!ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,reinterpret_cast<void*>(0x6000),true,armed),"different controller cannot consume release identity");
 Check(!armed.ability,"mismatched controller clears stale pairing");
 normalMock.canUse=true;ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,false,armed);
 auto savedOwner=normalMock.actor;normalMock.actor=reinterpret_cast<void*>(0x7000);
 Check(!ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,true,armed),"new scene owner never receives stale release ability");normalMock.actor=savedOwner;
 ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,false,armed);
 auto savedAbility=normalMock.ability;normalMock.ability=reinterpret_cast<void*>(0x8000);
 Check(!ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,true,armed),"replaced learned UObject never receives saved release pointer");normalMock.ability=savedAbility;
 ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,false,armed);
 normalMock.hasLearned=false;Check(!ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,true,armed),"unlearned or destroyed skill rejects stale cancellation identity");normalMock.hasLearned=true;
 ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,false,armed);
 normalMock.cls=0;Check(!ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,true,armed),"other profession release remains unchanged");normalMock.cls=6;
 armed={};Check(!ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,true,armed),"completed release clear prevents later duplicate release fallback");
 normalMock.canUse=false;
 Check(!ws::visual::ResolveSorcererNormalInput(nullptr,selector,access,controller,false,armed)&&!armed.ability,"failed new press clears earlier release authorization");
 std::array<std::uint8_t,16> mpPatch{};
 Check(ws::visual::BuildMpClassCheck(ws::visual::kMpClassCheck,mpPatch),"pinned MP material selector check");
 for(unsigned i=0;i<mpPatch.size();++i)Check(mpPatch[i]==(i==6?7:ws::visual::kMpClassCheck[i]),"only class-count immediate changes");
 auto wrongMp=ws::visual::kMpClassCheck;wrongMp[0]^=1;
 Check(!ws::visual::BuildMpClassCheck(wrongMp,mpPatch),"unknown/already-hooked MP selector rejected");
 auto page=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));Check(page!=nullptr,"mock executable page");
 constexpr wchar_t warrior[]=L"WA-",sorcerer[]=L"SO-";
 const unsigned char enter[]={0x8b,0xd1,0x83,0xea,0x05,0xe9,0x36,0,0,0};memcpy(page,enter,sizeof(enter));
 const unsigned char finish[]={0x4c,0x89,0xc0,0xc3};memcpy(page+0x20,finish,sizeof(finish));
 std::array<std::uint8_t,34> code{};
 Check(ws::visual::BuildPrefixThunk(code,reinterpret_cast<std::uintptr_t>(page+0x40),reinterpret_cast<std::uintptr_t>(page+0x20),reinterpret_cast<std::uintptr_t>(warrior),reinterpret_cast<std::uintptr_t>(sorcerer)),"build bounded relative thunk");
 memcpy(page+0x40,code.data(),code.size());DWORD old{};Check(VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old)!=0,"mock page RX");FlushInstructionCache(GetCurrentProcess(),page,4096);
 using Call=const wchar_t*(*)(int);for(int cls=-1;cls<=9;++cls)Check(wcscmp(reinterpret_cast<Call>(page)(cls),cls==6?sorcerer:warrior)==0,"only class6 selects SO");
 Check(wcscmp(warrior,L"WA-")==0,"global warrior prefix never edited");
 Check(!ws::visual::BuildPrefixThunk(code,0x100000000,0x300000000,1,2),"out-of-range branch rejected");
 Check(VirtualProtect(page,4096,PAGE_READWRITE,&old)!=0,"mock page editing");
 const unsigned char flagsEnter[]={0x8b,0xd1,0x83,0xea,0x05,0x9c,0x41,0x5a,0xe9,0x33,0,0,0};memcpy(page,flagsEnter,sizeof(flagsEnter));
 const unsigned char flagsFinish[]={0x9c,0x58,0x4c,0x31,0xd0,0xc3};memcpy(page+0x20,flagsFinish,sizeof(flagsFinish));
 Check(ws::visual::BuildPrefixThunk(code,reinterpret_cast<std::uintptr_t>(page+0x40),reinterpret_cast<std::uintptr_t>(page+0x20),reinterpret_cast<std::uintptr_t>(warrior),reinterpret_cast<std::uintptr_t>(sorcerer)),"rebuild flag-check thunk");
 memcpy(page+0x40,code.data(),code.size());VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old);FlushInstructionCache(GetCurrentProcess(),page,4096);
 using Flags=std::uint64_t(*)(int);for(int cls=-1;cls<=9;++cls)Check(reinterpret_cast<Flags>(page)(cls)==0,"all original condition flags preserved");
 VirtualFree(page,0,MEM_RELEASE);Check(argc==2,"candidate DLL argument");
 wchar_t root[MAX_PATH]{};GetModuleFileNameW(nullptr,root,MAX_PATH);auto slash=wcsrchr(root,L'\\');Check(slash!=nullptr,"test workspace");slash[1]=0;
 wchar_t dir[MAX_PATH]{},dll[MAX_PATH]{},ini[MAX_PATH]{},log[MAX_PATH]{};swprintf_s(dir,L"%spolicy-test-%lu",root,GetCurrentProcessId());CreateDirectoryW(dir,nullptr);
 swprintf_s(dll,L"%s\\ws_105_visual_patch.dll",dir);swprintf_s(ini,L"%s\\ws_105_visual_patch.ini",dir);swprintf_s(log,L"%s\\ws_105_visual_patch.log",dir);Check(CopyFileW(argv[1],dll,FALSE)!=0,"isolated policy DLL copy");
 WritePrivateProfileStringW(L"VisualPatch",L"Enabled",L"0",ini);auto module=LoadLibraryW(dll);Check(module!=nullptr,"load isolated DLL without patch side effects");
 using Start=DWORD(WINAPI*)();auto start=reinterpret_cast<Start>(GetProcAddress(module,"WsVisualPatchStart"));Check(start!=nullptr,"explicit exported start entry");
 Check(start()==ERROR_SERVICE_DISABLED,"disabled config makes no hook request");FreeLibrary(module);
 WritePrivateProfileStringW(L"VisualPatch",L"Enabled",L"1",ini);module=LoadLibraryW(dll);Check(module!=nullptr,"reload enabled policy DLL");start=reinterpret_cast<Start>(GetProcAddress(module,"WsVisualPatchStart"));
 Check(start&&start()==ERROR_REVISION_MISMATCH,"foreign executable refused");FreeLibrary(module);
 FILE* f{};_wfopen_s(&f,log,L"rb");Check(f!=nullptr,"disabled/rejection log created");char text[2048]{};if(f){fread(text,1,sizeof(text)-1,f);fclose(f);}Check(strstr(text,"disabled:")&&strstr(text,"rejected:"),"explicit disabled and rejection reasons");
 std::printf("%u preview patch policy/thunk checks passed; no game process was launched or modified\n",checks);return 0;
}
