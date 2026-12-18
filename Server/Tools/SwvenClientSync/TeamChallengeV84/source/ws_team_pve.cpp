#include "stdafx.h"
#include "ws_team_pve.h"
#include "ws_team_pve_policy.h"
#include "game_world.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "scene.h"
#include "scene_file_mgr.h"
#include "scene_data.h"
#include "team.h"
#include "item_bag.h"
#include "message_handler.h"
#include "money_def.h"
#include "trade.h"
#include <map>
#include <vector>
#include <algorithm>

namespace cqyh::team_pve {
namespace {
struct Ticket { UINT32 id,session; };
struct Request { UINT32 team; CScene* source; INT64 expires; std::vector<Ticket> members; };
struct Run { UINT32 team; INT64 expires,joinUntil; std::vector<Ticket> members; std::set<UINT32> admitted; Objective objective; bool finished=false; };
struct Admission { Ticket ticket; UINT32 team; UINT64 instance; INT64 expires; };
std::map<UINT32,Request> requests;
std::map<UINT32,Admission> admissions;
std::map<UINT64,Run> runs;
constexpr int Keeper=4808;
const char* Text(const char8_t* p){return reinterpret_cast<const char*>(p);}
void Say(CRole* r,CNpc* n,const char8_t* p){CCliMessageHandler::GetInstance().DoOpenDialog(r,n->GetObjID(),Text(p));}
int Day(){auto& w=CGameWorld::GetInstance();return int((INT64(w.GetGameTime())+w.GetTimeZone())/86400);}
UINT64 Key(CScene* s){return MakeSceneObjID(s->GetSceneTempID(),s->GetSceneID());}
bool Same(CRole* r,const Ticket& t){return r&&r->GetObjID()==t.id&&r->GetSessionID()==t.session;}
bool Ready(CRole* r){return r&&r->GetState()==rsPlaying&&!r->IsDead()&&!r->IsCasting()&&r->GetMoveState()!=CMS_STALL&&!r->GetTrade()->IsTrading();}
bool IsKeeper(CRole* r,CNpc* n){return r&&n&&n->GetNpcData()&&n->GetNpcData()->nTemplateID==Keeper&&r->GetScene()&&n->GetScene()==r->GetScene()&&r->GetScene()->GetSceneTempID()==147;}
bool Jump(CRole* r){return CGameWorld::GetInstance().JumpTo(r,Map,0,INT64(113536)*POINT_PER_CM,INT64(36352)*POINT_PER_CM,INT64(8192)*POINT_PER_CM,r->GetFaceDirection());}
void Fresh(CRole* r){if(r->GetVariable(DaySlot)!=Day()){r->SetVariable(DaySlot,Day());r->SetVariable(ScoreSlot,0);r->SetVariable(JoinVar,0);r->SetVariable(CompleteVar,0);r->SetVariable(ClaimVar,0);}}
bool AllHere(CScene* scene,const Run& run){
 auto& w=CGameWorld::GetInstance();auto* team=w.FindTeam(run.team);
 if(!team||run.members.size()<2||run.admitted.size()!=run.members.size()||team->GetMemberCount()!=int(run.members.size()))return false;
 for(const auto& t:run.members){auto* r=w.FindValidRole(t.id);if(!Same(r,t)||r->GetTeamID()!=run.team||r->GetScene()!=scene||r->GetState()!=rsPlaying)return false;}
 return true;
}
void Finish(CScene* scene,Run& run){
 if(run.finished||run.objective.deaths.size()!=Objective::Target||!AllHere(scene,run))return;
 run.finished=true;
 for(const auto& t:run.members){auto* r=CGameWorld::GetInstance().FindValidRole(t.id);Fresh(r);r->SetVariable(ScoreSlot,1);r->SetVariable(CompleteVar,1);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);r->Say(r->GetObjID(),cltTvShow,Text(u8"组队挑战初阶完成！返回盟重镇魔统领处，可领取今日挑战奖励。"));}
 scene->Close(120*GAME_FPS);
}
void Begin(CRole* r,CNpc* n){
 auto& w=CGameWorld::GetInstance();auto* team=w.FindTeam(r->GetTeamID());const auto now=w.GetGameFrame();
 const int weekday=(Day()+4)%7; // Green Activity 27: Sunday=0, open Monday/Friday.
 if(weekday!=1&&weekday!=5){Say(r,n,u8"蜘蛛长廊在每周一、周五开放，请在开放日组队前来。");return;}
 std::erase_if(requests,[now](const auto& e){return e.second.expires<=now;});
 if(!team||team->GetLeaderID()!=r->GetObjID()||team->GetMemberCount()<2){Say(r,n,u8"请组成至少两人的队伍，并由队长开启挑战。");return;}
 if(requests.contains(r->GetObjID())){Say(r,n,u8"正在开启挑战，请稍候。");return;}
 // Use the native team's capacity. No unrelated trial privilege/fee rules.
 Request request{team->GetTeamID(),r->GetScene(),now+25*GAME_FPS,{}};
 for(int i=0;i<team->GetMaxMemberCount();++i){auto id=team->GetMemberTable(i).dwRoleID;if(!id)continue;auto* m=w.FindValidRole(id);
  if(!Ready(m)||m->GetTeamID()!=team->GetTeamID()||m->GetScene()!=r->GetScene()||m->CanInteract(n)!=errSuccess){Say(r,n,u8"所有队员需要到镇魔统领附近，结束施法、交易或摆摊后再开启。");return;}
  if(m->GetLevel()<20||m->GetLevel()>55){Say(r,n,u8"蜘蛛长廊要求所有队员达到20级，且不超过55级。");return;}
  if(m->GetVariable(DaySlot)==Day()&&m->GetVariable(ClaimVar)){Say(r,n,u8"队伍中有人已经领取今日挑战奖励，请明日再来。");return;}
  request.members.push_back({id,m->GetSessionID()});
 }
 if(request.members.size()!=size_t(team->GetMemberCount())){Say(r,n,u8"队伍人数已变化，请重新确认。");return;}
 requests.emplace(r->GetObjID(),std::move(request));
 if(!Jump(r)){requests.erase(r->GetObjID());Say(r,n,u8"暂时无法开启挑战，请稍后再试。");}
}
void Claim(CRole* r,CNpc* n,int choice){
 if(!Ready(r)){Say(r,n,u8"请结束施法、交易或摆摊后再领奖。");return;}
 if(r->GetVariable(DaySlot)!=Day()||r->GetVariable(ScoreSlot)<1){Say(r,n,u8"今日尚未完成登记的组队挑战，无法领取奖励。");return;}
 if(r->GetVariable(ClaimVar)){Say(r,n,u8"今日挑战奖励已经领取，请明日再来。");return;}
 auto* bag=r->GetItemBag();if(bag->GetMoney(MONEYTYPE_01)>MAX_MONEY-Silver){Say(r,n,u8"银币已接近上限，请整理后再领奖。");return;}
 const int item=Choices[choice];const auto result=bag->AddItem(item,1,ITEMLOG_QUEST_REWARD,Keeper,TRUE);
 if(result!=errSuccess){r->ErrorCodeNotify(result,0,0);return;}
 const auto money=bag->AddMoney(MONEYTYPE_01,Silver,MONEYLOG_QUEST_REWARD,Keeper);
 if(money!=errSuccess){bag->DeleteItemId(item,1,ITEMLOG_QUEST_REWARD,FALSE,Keeper);r->ErrorCodeNotify(money,0,0);return;}
 r->AddExp(Experience,FALSE,FALSE);
 r->SetVariable(ClaimVar,1);if(r->GetVariable(Milestone)<1)r->SetVariable(Milestone,1);
 CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
 Say(r,n,u8"领取成功：80万经验、13000银币及所选绑定奖励已到账。");
}
}
const char* InteractionText(CRole* r,CNpc* n,std::string& s){
 if(!IsKeeper(r,n))return nullptr;
 s=Text(u8"<#Dft>与同伴协力挑战蜘蛛长廊初阶（每周一、周五）。成功消灭本次挑战区的全部11只怪物后，可回此领取每日奖励；领奖前可以重新挑战。<#SO:84001>开启蜘蛛长廊初阶<#SO/><#SO:84002>领取今日奖励<#SO/>");return s.c_str();
}
bool SelectOption(CRole* r,CNpc* n,int option,int& result){
 if(!IsKeeper(r,n)||option<84001||option>84005)return false;
 result=r->CanInteract(n);if(result!=errSuccess)return true;
 if(option==84001)Begin(r,n);
 else if(option==84002)Say(r,n,u8"每天只可领取一次。固定80万经验、13000银币，以下绑定奖励任选一项：<#SO:84003>屠魔之礼（屠魔令20、镇魔秘药1）<#SO/><#SO:84004>天材之礼（本职业铭文石1）<#SO/><#SO:84005>极品之礼（初级淬灵精华2）<#SO/>");
 else Claim(r,n,option-84003);
 return true;
}
void RoleEntered(CRole* r,CScene* s){
 if(s->GetSceneTempID()!=Map)return;auto& w=CGameWorld::GetInstance();const auto now=w.GetGameFrame();
 if(auto ticket=admissions.extract(r->GetObjID());!ticket.empty()){
  const auto& a=ticket.mapped();auto run=runs.find(Key(s));
  if(a.expires>now&&a.instance==Key(s)&&Same(r,a.ticket)&&r->GetTeamID()==a.team&&run!=runs.end()){run->second.admitted.insert(r->GetObjID());Fresh(r);r->SetVariable(JoinVar,1);}return;
 }
 auto pending=requests.extract(r->GetObjID());if(pending.empty())return;const auto& p=pending.mapped();auto* team=w.FindTeam(p.team);
 auto abort=[r](){r->Say(r->GetObjID(),cltTvShow,Text(u8"挑战开启失败：队伍或副本状态已变化，正在返回原处。"));r->JumpToReturnPos();};
 if(p.expires<=now||!team||team->GetLeaderID()!=r->GetObjID()||r->GetTeamID()!=p.team||team->GetMemberCount()!=int(p.members.size())||runs.contains(Key(s))){abort();return;}
 for(const auto& t:p.members){auto* m=w.FindValidRole(t.id);if(!Same(m,t)||m->GetTeamID()!=p.team||(m!=r&&(!Ready(m)||m->GetScene()!=p.source))){abort();return;}}
 // The stock group must have spawned completely. Partial/changed content cannot win.
 if(s->GetMediumGroupSpawnCount(1)!=int(Objective::Target)){abort();return;}
 Run run{p.team,now+30*60*GAME_FPS,now+25*GAME_FPS,p.members,{r->GetObjID()},{},false};runs.emplace(Key(s),std::move(run));Fresh(r);r->SetVariable(JoinVar,1);
 for(const auto& t:p.members)if(t.id!=r->GetObjID()){auto* m=w.FindValidRole(t.id);admissions.insert_or_assign(t.id,Admission{t,p.team,Key(s),now+25*GAME_FPS});if(!Jump(m))admissions.erase(t.id);}
}
void SceneTick(CScene* s){
 auto now=CGameWorld::GetInstance().GetGameFrame();
 if(s->GetSceneTempID()!=Map||(s->GetSceneID()+now)%GAME_FPS)return;
 std::erase_if(admissions,[now](const auto& e){return e.second.expires<=now;});
 auto found=runs.find(Key(s));if(found==runs.end())return;auto& run=found->second;
 if(!run.finished&&(now>=run.expires||(now>=run.joinUntil&&!AllHere(s,run)))){
  // Erase BEFORE Close: cleanup deaths must never complete an objective.
  runs.erase(found);s->Close(1);return;
 }
}
void SceneRemoved(CScene* s){if(s&&s->GetSceneTempID()==Map){const auto key=Key(s);runs.erase(key);std::erase_if(admissions,[key](const auto& e){return e.second.instance==key;});}}
void NpcDied(CNpc* n,CRole* killer,int deathCause){
 if(deathCause==cdrSuicide||!killer||!n||!n->GetScene()||n->GetScene()->GetSceneTempID()!=Map||!n->GetSpawnPoint())return;auto* s=n->GetScene();auto i=runs.find(Key(s));
 if(i==runs.end()||i->second.finished||CGameWorld::GetInstance().GetGameFrame()>=i->second.expires||!AllHere(s,i->second)||!n->GetNpcData()||n->GetNpcData()->nTemplateID<1410||n->GetNpcData()->nTemplateID>=1420)return;
 const auto member=std::find_if(i->second.members.begin(),i->second.members.end(),[killer](const Ticket& t){return Same(killer,t);});
 if(member==i->second.members.end()||killer->GetScene()!=s||killer->GetTeamID()!=i->second.team)return;
 if(i->second.objective.Record(n->GetObjID(),Map,n->GetSpawnPoint()->nMediumGroupID,n->GetHostID()!=0,n->IsPet()||n->IsSummoned(),n->IsDead()&&n->GetHp()<=0))Finish(s,i->second);
}
}


