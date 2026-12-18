#include "stdafx.h"
#include "ws_wushuang_runtime.h"
#include "role.h"
#include "quest_list.h"
#include "spell_book.h"
#include "spell_set.h"
#include "spell_config.h"
#include "game_world.h"
#include "item_bag.h"
#include "message_handler.h"
#include "chat_def.h"
#include "tabfile.h"
#include "scene.h"
#include "scene_data.h"
#include "trade.h"
#include "ws_achievement_conditions.h"
#include <map>
#include <cstring>
#include <limits>

namespace cqyh::wushuang {
namespace {
// Win64 223019. Keep the legacy error enum and other clients unchanged.
namespace native_error {
constexpr int errSpellEquipDisabled=1309;
constexpr int errSpellEquipMingwuSlotError=1338;
constexpr int errSpellNotExists=1284;
constexpr int errWushuangLearntAlready=1361;
constexpr int errWushuangMaxLevel=1369;
constexpr int errWushuangMingwuSpellUsedAlready=1371;
constexpr int errWushuangNeedUpgrade=1368;
constexpr int errWushuangNotLearnt=1362;
}
constexpr int FlagsSlot=2030;
constexpr unsigned Flag=1u<<21; // Current EROLE_VARIABLE_FLAG.E_rvf_WushuangEnabled.
struct Box {
 CRole* owner{};State state;
 unsigned tick=0,lastMap=0,session=0,nextRefresh=0;
 int sentWP=-1,sentMaximum=-1,sentRecovery=-1,sentRecoveryMs=-1,sentFlags=-1;
 std::vector<std::uint8_t> sentInfo;
};
std::map<unsigned,Box>& Boxes(){static auto* boxes=new std::map<unsigned,Box>;return *boxes;}
Box& For(CRole* role){auto& box=Boxes()[role->GetObjID()];if(box.owner!=role){box=Box{};box.owner=role;}return box;}
bool ValidRole(CRole* role){return role&&role->GetClass()>=0&&role->GetClass()<7;}
bool Operable(CRole* role){return ValidRole(role)&&!role->IsLoading()&&!role->IsDead()&&role->GetMoveState()!=CMS_STALL&&!role->GetTrade()->IsTrading();}
void Say(CRole* role,const char8_t* text){if(!role||!text)return;const char* s=reinterpret_cast<const char*>(text);CCliMessageHandler::GetInstance().DoChatMessage(role->GetSessionID(),"",0,role->GetObjID(),cltTvShow,s,int(std::strlen(s)+1));}
void At(std::vector<std::uint8_t>& out,unsigned offset,unsigned value,unsigned bytes){for(unsigned i=0;i<bytes;++i)out[offset+i]=std::uint8_t(value>>(8*i));}
bool Send(CRole* role,unsigned target,const std::vector<std::uint8_t>& frame){return CCliMessageHandler::GetInstance().DoWsAppearance(role,static_cast<UINT16>(target),reinterpret_cast<const char*>(frame.data()),UINT32(frame.size()),FALSE)!=FALSE;}
void Attribute(CRole* role,int id,int value){std::vector<std::uint8_t> frame(7);At(frame,0,78,2);frame[2]=std::uint8_t(id);At(frame,3,unsigned(value),4);Send(role,78,frame);}
void AppendSkill(std::vector<std::uint8_t>& out,const State& state,int id){
 const auto& p=state.skills[id-1];const auto* skill=data::FindSkill(id);
 Put(out,unsigned(id),2);Put(out,p.level,2);Put(out,state.active==id?1:0,2);Put(out,p.experience,4);
 for(int m:skill->mingwu){Put(out,unsigned(m),2);Put(out,m?p.level:0,2);Put(out,m?unsigned(state.BoundSpell(m)):0,4);}
}
std::vector<std::uint8_t> Info(const State& state){
 unsigned count=0;for(const auto& p:state.skills)if(p.level)++count;
 std::vector<std::uint8_t> out(42,0);At(out,0,408,2);At(out,6,count,4);
 // Native408 always materializes two unique-combat slots, then the appended
 // resonance list; vacant slots use -1, never a fabricated learned ability.
 // The first two drag slots are locked by MaxWP100/150. The remaining
 // displayed entries are learned parent skills not placed in either slot.
 out[4]=2;unsigned tail=0;
 for(unsigned i=0;i<8;++i)At(out,10+i*4,0xffffffffu,4);
 for(unsigned i=0;i<2;++i)At(out,10+i*4,unsigned(state.equipped[i]),4);
 for(int id=1;id<=5;++id)if(state.skills[id-1].level&&state.equipped[0]!=id&&state.equipped[1]!=id)At(out,18+tail++*4,unsigned(id),4);
 out[5]=std::uint8_t(tail);
 for(int id=1;id<=5;++id)if(state.skills[id-1].level)AppendSkill(out,state,id);
 At(out,2,unsigned(out.size()),2);return out;
}
void Flags(CRole* role,Box& box){
 const unsigned before=unsigned(role->GetVariable(FlagsSlot));
 const unsigned next=Unlocked(role)&&box.state.initialized?(before|Flag):(before&~Flag);
 if(next!=before){role->SetVariable(FlagsSlot,int(next));box.sentFlags=int(next);}
 else if(box.sentFlags!=int(next)){CCliMessageHandler::GetInstance().DoUpdateRoleVariable(role,FlagsSlot);box.sentFlags=int(next);}
}
void Changed(CRole* role,Box& box,int skill=0){
 effects::Refresh(role);Flags(role,box);
 const bool unlocked=Unlocked(role);const int actualMaximum=box.state.Maximum(Policy(),role->GetClass());
 if(unlocked){box.state.wp=std::clamp(box.state.wp,0,actualMaximum);for(int i=0;i<2;++i)if(actualMaximum<(i?150:100))box.state.equipped[i]=-1;}
 const int maximum=unlocked?actualMaximum:0,recovery=unlocked?Policy().recoveryAmount:0,period=unlocked?Policy().recoveryMs:0,visibleWP=unlocked?box.state.wp:0;
 if(box.sentMaximum!=maximum){Attribute(role,103,maximum);box.sentMaximum=maximum;}
 if(box.sentRecovery!=recovery){Attribute(role,104,recovery);box.sentRecovery=recovery;}
 if(box.sentRecoveryMs!=period){Attribute(role,105,period);box.sentRecoveryMs=period;}
 if(box.sentWP!=visibleWP){std::vector<std::uint8_t> wp(6);At(wp,0,406,2);At(wp,2,unsigned(visibleWP),4);if(Send(role,406,wp))box.sentWP=visibleWP;}
 if(skill&&box.state.skills[skill-1].level){std::vector<std::uint8_t> one;one.reserve(60);Put(one,407,2);AppendSkill(one,box.state,skill);Send(role,407,one);}
 auto info=Info(box.state);if(info!=box.sentInfo&&Send(role,408,info))box.sentInfo=std::move(info);
}
void SaveNormal(CRole* role){if(!CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE))WRN("WS Wushuang normal save request failed role=%u",role->GetObjID());}
int Reject(CRole* role,const char8_t* reason,int code=errItemCannotUse){Say(role,reason);return code;}
int CheckOperation(CRole* role){
 if(!Operable(role))return Reject(role,u8"当前状态无法操作无双战技，请结束交易或摆摊并等待角色就绪。");
 if(!Policy().enabled)return Reject(role,u8"无双战技配置未开放，请联系管理员。");
 if(role->GetLevel()<30)return Reject(role,u8"达到30级后才可操作无双战技。");
 if(!role->GetQuestList().IsQuestCompleted(2008))return Reject(role,u8"请先在古往今处完成天下无双（三）。");
 return errSuccess;
}
int Learn(CRole* role,int id){
 if(const int rc=CheckOperation(role);rc!=errSuccess)return rc;
 auto& box=For(role);const auto* skill=data::FindSkill(id);if(!skill)return errItemCannotUse;
 if(box.state.skills[id-1].level)return native_error::errWushuangLearntAlready;
 if(!CSpellConfig::GetInstance().FindSpellTemplate(skill->spell,1,0))return Reject(role,u8"该战技配置缺失，技能书未消耗。");
 auto* existing=role->GetSpellBook().GetSpellSet(skill->spell);
 if(!existing||existing->GetLevel()<0){const int result=role->LearnSpell(skill->spell,1,TRUE);if(result!=errSuccess)return result;}
 State next=box.state;next.skills[id-1].level=1;if(!next.active)next.active=std::uint8_t(id);box.state=next;

 Changed(role,box,id);return errSuccess;
}
}
const Rules& Policy(){
 static const Rules policy=[](){Rules value;char path[1024];snprintf(path,sizeof(path),"%s/setting/wushuang_rules.txt",CGameWorld::GetInstance().GetConfigPath());CTabFile tab;
  if(!tab.Init(path,0)){value.enabled=0;WRN("WS Wushuang missing explicit rules; feature remains disabled");return value;}
  struct Field{const char* name;int Rules::*member;};const Field fields[]={{"Enabled",&Rules::enabled},{"BaseMaxWP",&Rules::baseMaximum},{"FirstUnlockWP",&Rules::initial},{"RecoveryAmount",&Rules::recoveryAmount},{"RecoveryIntervalMs",&Rules::recoveryMs},{"BreakthroughMaxWP",&Rules::breakthroughMaximum},{"AllMingwuOnLearn",&Rules::allMingwuOnLearn},{"MingwuFollowParent",&Rules::mingwuFollowParent}};
  for(const auto& f:fields)if(!tab.ReadData(f.name,0,value.*f.member)){value=Rules{};value.enabled=0;return value;}
  if(!value.Valid()){value=Rules{};value.enabled=0;WRN("WS Wushuang invalid explicit rules; feature remains disabled");}return value;
 }();return policy;
}
const data::Params* Parameters(int spell,int level){
 static const auto values=[](){std::map<std::pair<int,int>,data::Params> out;for(const auto& p:data::Parameters)out[{p.spell,p.level}]=p;
  char path[1024];snprintf(path,sizeof(path),"%s/setting/wushuang_parameters.txt",CGameWorld::GetInstance().GetConfigPath());CTabFile tab;
  if(!tab.Init(path,0))return out;std::map<std::pair<int,int>,data::Params> supplied;
  for(int i=0;i<tab.GetRowCount();++i){data::Params p{};bool valid=tab.ReadData("SpellID",i,p.spell)&&tab.ReadData("Level",i,p.level)&&tab.ReadData("WP",i,p.wp)&&tab.ReadData("CooldownMs",i,p.cooldown);
   for(int n=0;n<12;++n){char col[8];snprintf(col,sizeof(col),"X%d",n+1);valid=tab.ReadData(col,i,p.x[n])&&valid;if(p.x[n]<-1000000||p.x[n]>1000000)valid=false;}
   const auto key=std::make_pair(p.spell,p.level);if(!valid||!out.count(key)||p.wp<0||p.wp>1000000||p.cooldown<0||p.cooldown>3600000||!supplied.emplace(key,p).second){WRN("WS Wushuang invalid parameter row=%d; original current-client values retained",i);return out;}}
  if(supplied.size()!=out.size()){WRN("WS Wushuang incomplete parameters; original current-client values retained");return out;}return supplied;
 }();const auto i=values.find({spell,level});return i==values.end()?nullptr:&i->second;
}
bool Unlocked(CRole* role){return ValidRole(role)&&Policy().enabled&&role->GetLevel()>=30&&role->GetQuestList().IsQuestCompleted(2008);}
State& Progress(CRole* role){return For(role).state;}
const data::Params* Mingwu(CRole* role,int id){if(!Unlocked(role))return nullptr;const auto& s=For(role).state;const int level=s.ActiveMingwuLevel(id);const auto* row=data::FindMingwu(id,role->GetClass());return row&&level?Parameters(row->spell,level):nullptr;}
bool Assigned(CRole* role,int id,int spell){return Mingwu(role,id)&&For(role).state.BoundSpell(id)==spell;}
void Refresh(CRole* role){
 if(!ValidRole(role)||role->IsLoading())return;auto& box=For(role);bool save=false;
 if(Unlocked(role)&&!box.state.initialized){box.state.initialized=true;box.state.wp=Policy().initial;box.state.recoveryRemainder=0;box.tick=CGameWorld::GetInstance().GetGameTick();save=true;}
 // A validated native learned entry predating WS01 is ownership evidence, not
 // permission to add another book or to refill WP on later logins.
 if(Unlocked(role))for(const auto& s:data::Skills){auto* learned=role->GetSpellBook().GetSpellSet(s.spell);if(learned&&learned->GetLevel()>=0&&!box.state.skills[s.id-1].level){box.state.skills[s.id-1].level=1;save=true;if(!box.state.active)box.state.active=std::uint8_t(s.id);}}
 Changed(role,box);if(save)SaveNormal(role);
}
void Sync(CRole* role){if(!ValidRole(role))return;auto& b=For(role);b.sentWP=b.sentMaximum=b.sentRecovery=b.sentRecoveryMs=b.sentFlags=-1;b.sentInfo.clear();Refresh(role);}
void AddWP(CRole* role,int amount){if(!Unlocked(role)||!amount)return;auto& box=For(role);box.state.wp=int(std::clamp<INT64>(INT64(box.state.wp)+amount,0,box.state.Maximum(Policy(),role->GetClass())));Changed(role,box);}
void Tick(CRole* role){
 if(!ValidRole(role)||role->IsLoading())return;auto& box=For(role);const unsigned now=CGameWorld::GetInstance().GetGameTick();
 if(box.nextRefresh&&INT32(now-box.nextRefresh)<0)return;box.nextRefresh=now+500;
 const unsigned elapsed=box.tick?now-box.tick:0;box.tick=now;
 if(Unlocked(role)&&box.state.initialized ){const auto period=unsigned(Policy().recoveryMs);const UINT64 total=UINT64(box.state.recoveryRemainder)+elapsed;box.state.recoveryRemainder=unsigned(total%period);if(total>=period&&Policy().recoveryAmount)AddWP(role,int((std::min)(UINT64(1000000),(total/period)*unsigned(Policy().recoveryAmount))));}
 const auto map=role->GetScene()?role->GetScene()->GetSceneTempID():0;
 if(box.session!=role->GetSessionID()||box.lastMap!=unsigned(map)){box.session=role->GetSessionID();box.lastMap=unsigned(map);box.sentWP=box.sentMaximum=box.sentRecovery=box.sentRecoveryMs=box.sentFlags=-1;box.sentInfo.clear();}
 Refresh(role);effects::Tick(role);
}
void Forget(CRole* role){if(!role)return;effects::Forget(role);for(auto i=Boxes().begin();i!=Boxes().end();)if(i->second.owner==role)i=Boxes().erase(i);else ++i;}
bool LearnBook(CRole* role,int item,int& result){const auto* row=data::FindBook(item);if(!row)return false;result=Learn(role,row->id);return true;}
int Handle(CRole* role,const unsigned char* p,unsigned size){
 if(!role||!p||size<2)return errItemCannotUse;const unsigned op=Read(p,2);if(op<306||op>310)return errItemCannotUse;
 if(size!=(op==307||op==309?6u:10u))return errItemCannotUse;
 if(const int rc=CheckOperation(role);rc!=errSuccess)return rc;
 auto& box=For(role);State next=box.state;const int first=int(Read(p+2,4)),second=size==10?int(Read(p+6,4)):0;
 if(op==308){
  if(first<1||first>5||!next.skills[first-1].level||second < -1||second>1)return Reject(role,u8"该战技或装载栏位不符合当前条件。");
  if(second>=0&&next.Maximum(Policy(),role->GetClass())<(second==0?100:150))return Reject(role,u8"无双之力上限尚未达到该装载栏位要求。");
  for(auto& id:next.equipped)if(id==first)id=-1;
  if(second>=0)next.equipped[second]=first;
 }
 else if(op==310){
  const auto* row=data::FindMingwu(first,role->GetClass());
  if(!row||!next.MingwuLevel(first))return native_error::errWushuangNotLearnt;
  if(row->passive)return native_error::errSpellEquipMingwuSlotError;
  if(second){
   bool supported=false;
   for(int id:row->support)if(id==second)supported=true;
   if(!supported)return native_error::errSpellEquipDisabled;
   auto* owned=role->GetSpellBook().GetSpellSet(second);
   if(!owned||owned->GetLevel()<0)return native_error::errSpellNotExists;
  }
  if(!next.SetBinding(first,second,role->GetClass()))return native_error::errWushuangMingwuSpellUsedAlready;
  if(box.state.BoundSpell(first)==second){
   box.sentInfo.clear();Changed(role,box,first/1000);return errSuccess;
  }
  box.sentInfo.clear();
 }
 else {
  auto* skill=next.Get(first);const auto* definition=data::FindSkill(first);if(!skill||!definition||!skill->level)return native_error::errWushuangNotLearnt;
  if(op==307)next.active=std::uint8_t(first);
  else {
   if(skill->level>=30)return native_error::errWushuangMaxLevel;
   const auto* grade=data::FindGrade(first,skill->level);if(!grade)return errItemCannotUse;
   int items[2]{},counts[2]{};
   if(op==309){
    if(skill->level%10!=9||skill->experience<unsigned(grade->experience)||!grade->breakItem[0]||!grade->breakItem[1])return Reject(role,u8"尚未达到突破条件，材料未消耗。");
    for(int n=0;n<2;++n){items[n]=grade->breakItem[n];counts[n]=grade->breakCount[n];}++skill->level;skill->experience=0;
   }else if(second==1){
    if(skill->experience<unsigned(grade->experience))return Reject(role,u8"战技经验尚未达到升级要求。");
    if(skill->level%10==9)return native_error::errWushuangNeedUpgrade;
    ++skill->level;skill->experience=0;
   }else if(second==0){
    if(skill->experience>=unsigned(grade->experience))return Reject(role,u8"当前经验已满，请先升级或突破，材料未消耗。");
    int total=0;for(int w:grade->weight)total+=w;if(total<=0)return errItemCannotUse;
    int roll=g_Random(total),gain=0;for(int n=0;n<4;++n){if(roll<grade->weight[n]){gain=grade->gain[n];break;}roll-=grade->weight[n];}if(gain<2||gain>8)return errItemCannotUse;
    skill->experience=(std::min)(unsigned(grade->experience),skill->experience+unsigned(gain));items[0]=grade->item;counts[0]=grade->count;
   }else return errItemCannotUse;
   // next is complete and all allocation is finished before any item debit.
   if(items[0]){const int spent=role->GetItemBag()->WsWushuangSpend(items[0],counts[0],items[1],counts[1]);if(spent!=errSuccess)return Reject(role,u8"所需材料不足，本次未进行修习或突破。",spent);}

  }
 }
 next.wp=(std::min)(next.wp,next.Maximum(Policy(),role->GetClass()));box.state=next;Changed(role,box,op==310?first/1000:((op==306||op==309)?first:0));SaveNormal(role);return errSuccess;
}
std::vector<std::uint8_t> Save(CRole* role){return role?Encode(For(role).state):std::vector<std::uint8_t>{};}
bool Load(CRole* role,const std::uint8_t* bytes,unsigned size){if(!ValidRole(role))return false;State parsed;if(!Decode(bytes,size,Policy(),role->GetClass(),parsed))return false;auto& box=For(role);box.state=parsed;box.tick=0;return true;}
}
