#include "stdafx.h"
#include "ws_team_pve.h"
#include "ws_brother.h"
#include "ws_team_effects.h"
#include "spell_instance.h"
#include "aura_instance.h"
#include "ws_team_pve_policy.h"
#include "ws_team_pve_encounters.h"
#include "ws_team_pve_mechanics.h"
#include "spell_config.h"
#include "missile.h"
#include "region.h"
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
#include "dungeon_data.h"
#include "ai_processor.h"
#include <map>
#include <vector>
#include <set>
#include <algorithm>
#include <string>

namespace cqyh::team_pve {
namespace {
// Client Green Activity 7/20/27/31. Days use Sunday=0 and match the current
// client helper descriptions, not the differently tuned reference NPC6242.
struct Activity { int map,join,complete,claim,minLevel,maxLevel,minPeople,maxPeople,minutes,stages,days; bool firstFee,once; const char8_t* name; };
constexpr Activity Activities[]{
 {73,887,433,888,20,55,2,3,20,3,(1<<1)|(1<<5),false,true,u8"蜘蛛长廊"},
 {80,416,635,840,25,50,2,3,20,15,(1<<2)|(1<<6),false,false,u8"屠魔大厅"},
 {76,803,606,712,35,55,4,6,60,9,(1<<0)|(1<<4),true,false,u8"九层魔塔"},
 {36,988,137,990,30,60,3,6,60,7,(1<<3),true,false,u8"魔龙幻境"},
 {120,803,606,712,35,55,4,6,5,1,(1<<0)|(1<<4),true,false,u8"魔塔秘境"}
};
int Stages(int activity,int difficulty){
 if(activity==1&&difficulty)return 2;
 if(activity==3&&difficulty)return difficulty==1?4:2;
 return Activities[activity].stages;
}
int Minutes(int activity,int difficulty){
 return Activities[activity].minutes;
}
const char8_t* Mode(int index,int difficulty){
 if(!difficulty)return u8"标准";
 if(index==1)return difficulty==1?u8"标准秘境":u8"进阶秘境";
 if(index==2&&difficulty==2)return u8"困难";
 return difficulty==1?u8"进阶":u8"困难";
}
bool Eligible(int index,int score){
 const int difficulty=score/1000-1,stage=score%1000;
 if((index==2||index==4)&&score==4010)return true;
 if(difficulty<0||difficulty>2||stage<1||stage>Stages(index,difficulty))return false;
 return index!=3||stage==Stages(index,difficulty);
}
struct Ticket { UINT32 id,session; };
struct Request { UINT32 team; UINT64 source; int day,activity,difficulty,payment; INT64 expires; std::vector<Ticket> members; };
struct Field {
 UINT32 id,owner;int model,radius,hit;INT64 next,interval,until,x,y;
 std::set<UINT32> touched;
};
struct Run {
 std::vector<Field> fields;
 UINT32 runes[3]{},burstOwner=0;
 INT64 burstUntil=0,nextBurst=0,bindUntil=0,nextBoss=0;
 std::set<UINT32> bound,summoned;
 UINT32 team; int day,activity,difficulty,payment; INT64 expires,joinUntil,next=0,waveStarted=0,shieldUntil=0;
 std::vector<Ticket> members;std::set<UINT32> admitted,alive;int stage=0;UINT32 defender=0,rune=0;
 std::map<int,UINT32> towerActors;std::set<UINT32> towerFields;INT64 nextTower=0,nextTrap=0;std::map<UINT32,std::pair<int,INT64>> traps;
 bool started=false,finished=false,shieldUsed=false;
};
struct Admission { Ticket ticket; UINT32 team; UINT64 instance; INT64 expires; };
std::map<UINT32,Request> requests;
std::map<UINT32,Admission> admissions;
std::map<UINT64,Run> runs;
constexpr int Keeper=4808,Fee=50000,Talisman=90226;
const char* Text(const char8_t* p){return reinterpret_cast<const char*>(p);}
void Say(CRole* r,CNpc* n,const std::string& p){CCliMessageHandler::GetInstance().DoOpenDialog(r,n->GetObjID(),p.c_str());}
void Say(CRole* r,CNpc* n,const char8_t* p){Say(r,n,std::string(Text(p)));}
int Day(){auto& w=CGameWorld::GetInstance();return int((INT64(w.GetGameTime())+w.GetTimeZone())/86400);}
int Stamp(){return int(INT64(Day())*86400-CGameWorld::GetInstance().GetTimeZone());}
UINT64 Key(CScene* s){return MakeSceneObjID(s->GetSceneTempID(),s->GetSceneID());}
int ActivityIndex(int map){for(int i=0;i<5;++i)if(Activities[i].map==map)return i;return -1;}
bool Same(CRole* r,const Ticket& t){return r&&r->GetObjID()==t.id&&r->GetSessionID()==t.session;}
bool Ready(CRole* r){return r&&r->GetState()==rsPlaying&&!r->IsDead()&&!r->IsCasting()&&r->GetMoveState()!=CMS_STALL&&!r->GetTrade()->IsTrading();}
bool IsKeeper(CRole* r,CNpc* n){
 if(!r||!n||!n->GetNpcData()||n->GetNpcData()->nTemplateID!=Keeper||!r->GetScene()||n->GetScene()!=r->GetScene())return false;
 const int map=r->GetScene()->GetSceneTempID();return map==147||map==143||map==102;
}
void Fresh(CRole* r,int index){
 const auto& a=Activities[index];if(r->GetVariable(a.join)==Stamp())return;
 // Upgrade only the previous implementation's genuine same-day spider record.
 if(index==0&&r->GetVariable(a.join)==1&&r->GetVariable(DaySlot)==Day()){
  r->SetVariable(a.join,Stamp());r->SetVariable(a.complete,r->GetVariable(ScoreSlot)?1001:0);r->SetVariable(a.claim,r->GetVariable(a.claim)?Stamp():0);return;
 }
 r->SetVariable(a.complete,0);r->SetVariable(a.claim,0);
}
bool AllHere(CScene* scene,const Run& run){
 auto& w=CGameWorld::GetInstance();auto* team=w.FindTeam(run.team);
 if(!team||run.admitted.size()!=run.members.size()||team->GetMemberCount()!=int(run.members.size()))return false;
 for(const auto& t:run.members){auto* r=w.FindValidRole(t.id);if(!Same(r,t)||r->GetTeamID()!=run.team||r->GetScene()!=scene||r->GetState()!=rsPlaying)return false;}
 return true;
}
void Notify(Run& run,const std::string& text){for(const auto& t:run.members){auto* r=CGameWorld::GetInstance().FindValidRole(t.id);if(Same(r,t))r->Say(r->GetObjID(),cltTvShow,text.c_str());}}
const Encounter* EncounterFor(int index,int difficulty,int stage){
 for(const auto& e:Encounters)if(e.map==Activities[index].map&&e.difficulty==difficulty&&e.stage==stage)return &e;return nullptr;
}
bool Jump(CRole* r,int activity,int difficulty,int sceneId=0){
 const auto* e=EncounterFor(activity,difficulty,1);if(!e)return false;
 return CGameWorld::GetInstance().JumpTo(r,Activities[activity].map,sceneId,INT64(e->x)*POINT_PER_CM,INT64(e->y)*POINT_PER_CM,INT64(e->z)*POINT_PER_CM,r->GetFaceDirection());
}
bool CanPay(CRole* r,const Activity& a,int payment){
 if(a.firstFee&&r->GetVariable(a.join)==Stamp())return true;
 return payment==0?r->GetItemBag()->GetMoney(MONEYTYPE_02)>=Fee:r->GetItemBag()->GetItemCount(Talisman)>=2;
}
bool PayAll(Run& run){
 const auto& a=Activities[run.activity];auto& w=CGameWorld::GetInstance();
 // The game-world thread owns the full operation. Validate EVERY member before
 // consuming anything; no yields, network callbacks, or scene transfer occur here.
 for(const auto& t:run.members){auto* r=w.FindValidRole(t.id);if(!Same(r,t)||!CanPay(r,a,run.payment))return false;}
 for(const auto& t:run.members){auto* r=w.FindValidRole(t.id);if(a.firstFee&&r->GetVariable(a.join)==Stamp())continue;
  const int result=run.payment==0?r->GetItemBag()->SubMoney(MONEYTYPE_02,Fee,MONEYLOG_QUEST_REWARD,Keeper):r->GetItemBag()->DeleteItemId(Talisman,2,ITEMLOG_QUEST_REWARD,FALSE,Keeper);
  if(result!=errSuccess){CRI("WS108 team admission payment failed after preflight role=%u map=%d result=%d",t.id,a.map,result);return false;}
 }
 for(const auto& t:run.members){auto* r=w.FindValidRole(t.id);r->SetVariable(a.join,Stamp());CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);}
 return true;
}
// brother_task.txt 5..8 require both a joint run and a paid-out claim.
// Map 120 is the bonus floor of 76, not task 10 (map 128).
constexpr int BrotherClaimSlot=1069;
constexpr int BrotherBit(int activity){
    return activity==0?2:activity==1?1:activity==3?4:(activity==2||activity==4)?8:0;
}
static_assert(BrotherBit(0)==2&&BrotherBit(1)==1&&BrotherBit(2)==8&&BrotherBit(3)==4&&BrotherBit(4)==8);
int BrotherReceipt(CRole* r){
    const int packed=r->GetVariable(BrotherClaimSlot);
    return packed>0 && packed/16==Day()?packed%16:0;
}
void Record(Run& run){
 const auto& a=Activities[run.activity];const int score=run.activity==4?4010:(run.difficulty+1)*1000+run.stage;
 for(const auto& t:run.members){auto* r=CGameWorld::GetInstance().FindValidRole(t.id);if(!Same(r,t))continue;
  Fresh(r,run.activity);const int old=r->GetVariable(a.complete);
  // Record follows the existing AllHere/death/defender checks. Keep eligibility
  // across a later non-brother run and through logout before claiming.
  if(run.activity!=4 && Eligible(run.activity,score) && cqyh::brother::Together(r)){
    const int mask=BrotherReceipt(r),bit=BrotherBit(run.activity);
    if(!(mask&bit))r->SetVariable(BrotherClaimSlot,Day()*16+(mask|bit));
  }
  if((run.activity==3||run.activity==1)?score>old:
     (old%1000<run.stage||(old%1000==run.stage&&old<score)))r->SetVariable(a.complete,score);
  CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
 }
}
#include "ws_team_ai.inc"
CAuraInstance* Aura(CCharacter* target,int id,int ms,int stacks=1,CCharacter* source=nullptr){
 auto* info=CSpellConfig::GetInstance().FindAuraTemplate(id);
 if(!info||!target||target->IsDead())return nullptr;
 if(!source)source=target;
 return target->AppendAura(info,source,source->GetObjID(),nullptr,CONVERT_TIME(ms),stacks,0,0);
}
void EndEffects(CScene* s,Run& run){
 auto& world=CGameWorld::GetInstance();
 for(auto& f:run.fields)if(auto* m=world.FindMissile(f.id);m&&m->GetScene()==s&&m->GetOwnerID()==f.owner&&m->GetTemplateID()==f.model)m->DeleteSelf();
 run.fields.clear();
 for(auto id:run.bound)if(auto* n=world.FindNpc(id);n&&n->GetScene()==s)n->DecControlCount(cclFreeze);
 run.bound.clear();
 if(run.activity==2||run.activity==4)for(const auto& t:run.members){
  auto* m=world.FindValidRole(t.id);if(!Same(m,t))continue;
  for(int id:{2563,2571})if(auto* a=m->GetFirstAura(id))m->RemoveAura(a,TRUE);
 }
}
constexpr int runeIDs[]{7003,6519,7007};
constexpr const char8_t* runeNames[]{u8"爆裂符文",u8"禁锢符文",u8"强化符文"};
void DropRune(CScene* s,Run& run,CRole* killer){
 std::vector<int> vacant;
 for(int k=0;k<3;k++){
  auto* old=CGameWorld::GetInstance().FindNpc(run.runes[k]);
  if(!old||old->GetScene()!=s||old->IsDead())vacant.push_back(k);
 }
 if(vacant.empty()){Notify(run,Text(u8"场上已有三种符文，请先使用。"));return;}
 const auto k=vacant[g_Random(int(vacant.size()))%vacant.size()];
 auto* n=s->SpawnNpc(runeIDs[k],killer->GetX()+GRID_WIDTH,killer->GetY()+GRID_WIDTH,killer->GetZ(),0,0,nullptr);
 if(!n)n=s->SpawnNpc(runeIDs[k],killer->GetX(),killer->GetY(),killer->GetZ(),0,0,nullptr);
 if(!n)return;
 run.runes[k]=n->GetObjID();Notify(run,std::string(Text(u8"符文虫已被击杀，掉落了"))+Text(runeNames[k])+Text(u8"！"));
}
bool UseRune(CRole* r,CNpc* n,int k,int& result){
 auto p=runs.find(Key(r->GetScene()));
 if(p==runs.end()||p->second.activity!=3)return false;
 auto& run=p->second;
 if(n->GetScene()!=r->GetScene()||run.runes[k]!=n->GetObjID()||!run.admitted.contains(r->GetObjID())||!n->GetNpcData()||n->GetNpcData()->nTemplateID!=runeIDs[k])return false;
 result=r->CanInteract(n);if(result!=errSuccess)return true;
 auto& w=CGameWorld::GetInstance();auto* d=w.FindNpc(run.defender);
 if(!run.started||run.finished||run.day!=Day()||w.GetGameFrame()>=run.expires||!AllHere(r->GetScene(),run)||!d||d->IsDead()||d->GetScene()!=r->GetScene())return true;
 if(k==0){
  for(int id:{2092,2146,2250})Aura(d,id,10000);
  run.burstOwner=r->GetObjID();run.burstUntil=w.GetGameFrame()+10*GAME_FPS;
  run.nextBurst=w.GetGameFrame();
 }else if(k==1){
  for(auto id:run.alive)if(auto* m=w.FindNpc(id);m&&!m->IsDead()&&m->GetScene()==r->GetScene()){
   Aura(m,42450,10000);
   if(run.bound.insert(id).second)m->IncControlCount(cclFreeze);
  }
  run.bindUntil=w.GetGameFrame()+10*GAME_FPS;
 }else{
  if(d->GetHp()>=d->GetAttr(catMaxHp)){Say(r,n,u8"城主体力已满，暂时无需使用。");return true;}
  d->ChangeHp(2000,cdrRecovery);
 }
 run.runes[k]=0;n->DeleteSelf();Notify(run,std::string(Text(runeNames[k]))+Text(u8"已激活。"));return true;
}
bool Near(CCharacter* a,CCharacter* b,int cells){
 const auto dx=(a->GetX()-b->GetX())/POINT_PER_CM,dy=(a->GetY()-b->GetY())/POINT_PER_CM;
 return dx*dx+dy*dy<=INT64(cells)*cells*128*128;
}
constexpr int FieldMark=0x5445414d;
void Pulse(CCharacter* n,CCharacter* t,int visual,bool magic){
 if(!n||!t||n->IsDead()||t->IsDead()||n->GetScene()!=t->GetScene()||!n->CanAttack(t))return;
 auto* tmpl=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(visual,0,0);if(!tmpl)return;
 CSpellCopy spell;tmpl->CopyTo(&spell);
 spell.SetAttr(satCastType,spctPassive);spell.SetAttr(satLockType,spltObject);
 spell.SetAttr(satAttackType,magic?spatMag:spatPhy);spell.SetAttr(satJudgeType,spjtDirectly);
 spell.SetAttr(satTargetObjType,(1<<otRole)|(1<<otNpc));spell.SetAttr(satTargetRelationship,1<<sptrEnemy);
 spell.SetAttr(satRangeType,sprtSingle);spell.SetAttr(satMaxTargetCount,1);
 spell.SetAttr(satMinDistance,0);spell.SetAttr(satMinGrids,0);
 spell.SetAttr(satMaxDistance,128*64);spell.SetAttr(satMaxGrids,64);
 spell.SetAttr(satOnCast,105);spell.SetAttr(satBeforeEffect,0);spell.SetAttr(satAfterEffect,0);
 spell.SetAttr(satSelfCoolDown,0);spell.SetAttr(satEventCoolDown,0);spell.SetAttr(satSpeed,0);
 spell.SetAttr(satOnPrepare,0);spell.SetX(3,FieldMark);
 n->CastInstantSpell(n,&spell,t,t->GetX(),t->GetY(),t->GetZ());
}
void Ground(Run& run,CNpc* n,CSpellInstance* spell,CCharacter* target,int model,int delay,int interval,int lifetime,int radius,int hit,int direction){
 auto* data=CDataManager<MISSILE_DATA>::GetInstance().GetData(model);if(!data)return;
 auto& w=CGameWorld::GetInstance();auto* m=w.NewMissile();if(!m)return;
 if(!m->Init(data,n,spell,target->GetX(),target->GetY(),target->GetZ(),direction,CONVERT_TIME(lifetime))){
  m->UnInit();w.DelMissile(m);return;
 }
 run.fields.push_back({m->GetObjID(),n->GetObjID(),model,radius,hit,w.GetGameFrame()+CONVERT_TIME(delay),CONVERT_TIME(interval),w.GetGameFrame()+CONVERT_TIME(lifetime),target->GetX(),target->GetY(),{}});
}
void EffectTick(CScene* s,Run& run,INT64 now){
 auto& w=CGameWorld::GetInstance();
 if(!run.started||run.finished||now>=run.expires)return;
 if(!run.bound.empty()&&now>=run.bindUntil){
  for(auto id:run.bound)if(auto* n=w.FindNpc(id);n&&n->GetScene()==s)n->DecControlCount(cclFreeze);
  run.bound.clear();
 }
 if(run.burstUntil>now&&now>=run.nextBurst){
  run.nextBurst=now+GAME_FPS;
  if(auto* d=w.FindNpc(run.defender);d&&!d->IsDead()&&d->GetScene()==s){
   auto ids=run.alive;auto* owner=w.FindValidRole(run.burstOwner);
   for(auto id:ids)if(auto* n=w.FindNpc(id);n&&!n->IsDead()&&n->GetScene()==s&&Near(n,d,4)&&owner&&owner->GetScene()==s&&owner->GetTeamID()==run.team)Pulse(owner,n,4333,false);
  }
 }
 std::erase_if(run.fields,[&](Field& f){
  auto* n=w.FindNpc(f.owner);
  if(!n||n->GetScene()!=s||n->IsDead()||now>f.until)return true;
  if(now<f.next)return false;
  if(auto* m=w.FindMissile(f.id);m&&m->GetScene()==s&&m->GetTemplateID()==f.model&&m->GetOwnerID()==f.owner){f.x=m->GetX();f.y=m->GetY();}
  else if(f.model==55081||f.model==39060)return true;
  for(auto& ticket:run.members){
   auto* t=w.FindValidRole(ticket.id);if(!Same(t,ticket)||t->GetScene()!=s||t->IsDead())continue;
   const auto dx=(t->GetX()-f.x)/POINT_PER_CM,dy=(t->GetY()-f.y)/POINT_PER_CM;
   if(dx*dx+dy*dy>INT64(f.radius)*f.radius*128*128)continue;
   if(f.model==55081&&!f.touched.insert(ticket.id).second)continue;
   Pulse(n,t,f.hit,f.model==38460||f.model==39060);
  }
  f.next=now+f.interval;
  return !f.interval;
 });
}


// Fixed fire towers are independent hazards, never part of run.alive.
// Fixed fire towers use the reference points. Rotating hazards use rebuilt cells.
// The original trap volumes are absent. Use the current floor's PHX-checked
// encounter cells, without persisting point spawns or contributing to kills.
void RetireTraps(CScene* scene,Run& run,INT64 now,bool all){
 auto& world=CGameWorld::GetInstance();
 for(auto i=run.traps.begin();i!=run.traps.end();){
  auto* actor=world.FindNpc(i->first);
  if(!actor||actor->GetScene()!=scene||!actor->GetNpcData()||actor->GetNpcData()->nTemplateID!=i->second.first){i=run.traps.erase(i);continue;}
  if(!all&&now<i->second.second){++i;continue;}
  std::set<UINT32> fields;
  auto find=[&](CMissile* field)->BOOL{
   if(field->GetOwnerID()==actor->GetObjID())fields.insert(field->GetObjID());return TRUE;
  };
  if(actor->GetRegion())actor->GetRegion()->TraverseMissile(find);
  for(auto id:fields)if(auto* field=world.FindMissile(id))field->DeleteSelf();
  actor->DeleteSelf();i=run.traps.erase(i);
 }
}
void TrapCycle(CScene* scene,Run& run,INT64 now){
 RetireTraps(scene,run,now,false);
 const int floor=run.stage+1;
 if(floor<5||floor>9||run.next||!run.nextTrap||now<run.nextTrap||run.alive.empty())return;
 const int periods[]{30-2*floor,25-2*floor,35-3*floor};
 run.nextTrap=now+periods[run.difficulty]*GAME_FPS;
 const auto* wave=EncounterFor(2,run.difficulty,floor);
 if(!wave||wave->npcs.empty())return;
 const int ids[]{2140,2141,2692,2693};
 const char8_t* names[]{u8"落石",u8"炸弹",u8"索命金轮",u8"燃魂之火"};
 const int kind=g_Random(4)%4;
 const auto& cell=wave->npcs[g_Random(int(wave->npcs.size()))%wave->npcs.size()];
 auto* trap=scene->SpawnNpc(ids[kind],INT64(cell.x)*POINT_PER_CM,INT64(cell.y)*POINT_PER_CM,INT64(cell.z)*POINT_PER_CM,0,0,nullptr);
 if(!trap)return;
 trap->SetGenerateDrop(FALSE);
 run.traps[trap->GetObjID()]={ids[kind],now+(kind==2?18:12)*GAME_FPS};
 Notify(run,std::string(Text(names[kind]))+Text(u8"机关出现，请注意躲避！"));
 // 2141 keeps its timed bomb AI. The other
 // three are stationary. Use CastSpell so the OnPrepare missile tree runs.
 if(kind==1)return;
 if(kind==0){if(!trap->SetAIProcessor(9700)||!trap->GetAIProcessor())return;trap->GetAIProcessor()->CallInitBT();}
 auto* spell=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(kind==2?5802:3846,0,0);
 CRole* target=nullptr;INT64 nearest=INT64(10000)*10000+1;
 for(const auto& t:run.members){
  auto* m=CGameWorld::GetInstance().FindValidRole(t.id);
  if(!Same(m,t)||m->GetScene()!=scene||m->IsDead())continue;
  const auto dx=(trap->GetX()-m->GetX())/POINT_PER_CM,dy=(trap->GetY()-m->GetY())/POINT_PER_CM;
  if(dx*dx+dy*dy<nearest){nearest=dx*dx+dy*dy;target=m;}
 }
 if(spell&&target)trap->CastSpell(spell,target,target->GetX(),target->GetY(),target->GetZ());
}
void ClearFixedTowers(CScene* scene,Run& run){
 RetireTraps(scene,run,0,true);run.nextTrap=0;
 auto& world=CGameWorld::GetInstance();
 std::set<UINT32> owners;for(const auto& entry:run.towerActors)owners.insert(entry.second);
 for(auto id:run.towerFields)if(auto* field=world.FindMissile(id))
  if(field->GetScene()==scene&&field->GetTemplateID()==49130&&owners.contains(field->GetOwnerID()))field->DeleteSelf();
 for(auto id:owners)if(auto* tower=world.FindNpc(id))
  if(tower->GetScene()==scene&&tower->GetNpcData()&&tower->GetNpcData()->nTemplateID==2691)tower->DeleteSelf();
 run.towerFields.clear();run.towerActors.clear();run.nextTower=0;
}
bool FixedTowerCycle(CScene* scene,Run& run,INT64 now){
 const int floor=run.stage+1;if(run.activity!=2||floor<5||floor>9)return true;
 run.nextTower=now+(60-floor*(2+run.difficulty))*GAME_FPS;auto& world=CGameWorld::GetInstance();
 CSpell* fire=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(4913,0,0);if(!fire)return false;
 std::erase_if(run.towerFields,[&world](UINT32 id){return world.FindMissile(id)==nullptr;});
 for(int i=0;i<int(sizeof(FixedTowers)/sizeof(FixedTowers[0]));++i){const auto& p=FixedTowers[i];if(p.floor!=floor)continue;
  CNpc* tower=nullptr;if(auto previous=run.towerActors.find(i);previous!=run.towerActors.end()){
   auto* existing=world.FindNpc(previous->second);if(existing&&!existing->IsDead()&&existing->GetScene()==scene&&existing->GetNpcData()&&existing->GetNpcData()->nTemplateID==2691)tower=existing;}
  if(!tower){tower=scene->SpawnNpc(2691,INT64(p.x)*POINT_PER_CM,INT64(p.y)*POINT_PER_CM,INT64(p.z)*POINT_PER_CM,0,0,nullptr);if(!tower)return false;run.towerActors.insert_or_assign(i,tower->GetObjID());tower->SetGenerateDrop(FALSE);}
  // Native CastInstantSpell runs4913's Char7, preserving the real missile
  // resource,15s lifetime and1s tick; no direct HP or synthetic hit packet.
  if(tower->CastInstantSpell(tower,fire,nullptr,tower->GetX(),tower->GetY(),tower->GetZ())!=errSuccess)return false;
  auto remember=[&run,tower](CMissile* field)->BOOL{if(field->GetOwnerID()==tower->GetObjID()&&field->GetTemplateID()==49130)run.towerFields.insert(field->GetObjID());return TRUE;};
  if(tower->GetRegion())tower->GetRegion()->TraverseMissile(remember);
 }
 return true;
}
void Fail(CScene* s,Run& run,const char8_t* reason){ClearFixedTowers(s,run);EndEffects(s,run);run.finished=true;Notify(run,Text(reason));s->Close(5*GAME_FPS);}
bool SpawnStage(CScene* s,Run& run){
 if(run.activity==2)ClearFixedTowers(s,run);
 const auto* e=EncounterFor(run.activity,run.difficulty,run.stage+1);if(!e||e->npcs.empty())return false;
 if(run.activity==0||run.activity==2){
  for(const auto& t:run.members){auto* r=CGameWorld::GetInstance().FindValidRole(t.id);if(!Same(r,t)||!r->JumpTo(INT64(e->x)*POINT_PER_CM,INT64(e->y)*POINT_PER_CM,INT64(e->z)*POINT_PER_CM,r->GetFaceDirection()))return false;}
 }
 // A spawn is counted by its actual object identity. Partial spawns cannot win,
 // unrelated pets/ambient monsters and cleanup suicides never advance a run.
 for(const auto& p:e->npcs){auto* n=s->SpawnNpc(p.id,INT64(p.x)*POINT_PER_CM,INT64(p.y)*POINT_PER_CM,INT64(p.z)*POINT_PER_CM,0,0,nullptr);if(!n)return false;
  const int ai=InstanceAI(p.id);if(ai){if(!n->SetAIProcessor(ai)||!n->GetAIProcessor())return false;n->GetAIProcessor()->CallInitBT();}
  run.alive.insert(n->GetObjID());
  if(const int birth=BirthAura(p.id);birth)Aura(n,birth,360000);
  if(run.defender){auto* d=CGameWorld::GetInstance().FindNpc(run.defender);if(d){n->GetThreatList().ModifyThreatValue(d,100000);if(n->GetAIProcessor())n->GetAIProcessor()->SetTargetID(d->GetObjID());}}
 }
 if(run.activity==3&&run.difficulty&&run.stage+1==Stages(run.activity,run.difficulty))
  Notify(run,Text(u8"梦魇鬼将现身！请在它靠近城主之前击败它。"));
 run.next=0;run.waveStarted=CGameWorld::GetInstance().GetGameFrame();if(run.activity==2&&run.stage+1>=5){
  run.nextTower=run.waveStarted;
  run.nextTrap=run.waveStarted+5*GAME_FPS;
 }
 Notify(run,std::string(Text(Activities[run.activity].name))+Text(u8"第")+std::to_string(run.stage+1)+Text(u8"层／波已开始。"));return true;
}
void Begin(CRole* r,CNpc* n,int index,int difficulty,int payment){
 auto& w=CGameWorld::GetInstance();auto* team=w.FindTeam(r->GetTeamID());const auto now=w.GetGameFrame();const auto& a=Activities[index];
 if(!(a.days&(1<<((Day()+4)%7)))){Say(r,n,std::string(Text(a.name))+Text(u8"今日未开放，请查看活动面板的开放日期。"));return;}
 const auto local=INT64(w.GetGameTime())+w.GetTimeZone();if(local%86400>=23*3600+30*60){Say(r,n,u8"今日挑战开启时间已结束，请在下一开放日23:30前前来。");return;}
 const auto* dungeon=CDataManager<DUNGEON_DATA>::GetInstance().GetData(a.map);
 if(!dungeon||!team||team->GetLeaderID()!=r->GetObjID()||team->GetMemberCount()<a.minPeople||team->GetMemberCount()>a.maxPeople||team->GetMemberCount()>dungeon->nRoleLimit){Say(r,n,std::string(Text(a.name))+Text(u8"要求由队长带领")+std::to_string(a.minPeople)+"-"+std::to_string(a.maxPeople)+Text(u8"名队员开启。"));return;}
 std::erase_if(requests,[now](const auto& e){return e.second.expires<=now;});
 if(requests.contains(r->GetObjID())){Say(r,n,u8"正在开启挑战，请稍候。");return;}
 Request request{team->GetTeamID(),Key(r->GetScene()),Day(),index,difficulty,payment,now+25*GAME_FPS,{}};
 for(int i=0;i<team->GetMaxMemberCount();++i){auto id=team->GetMemberTable(i).dwRoleID;if(!id)continue;auto* m=w.FindValidRole(id);
  if(!Ready(m)||m->GetTeamID()!=team->GetTeamID()||m->GetScene()!=r->GetScene()||m->CanInteract(n)!=errSuccess){Say(r,n,u8"所有队员需要到镇魔统领附近，结束施法、交易或摆摊后再开启。");return;}
  Fresh(m,index);
  if(index==4&&(m->GetVariable(a.join)!=Stamp()||m->GetVariable(a.complete)%1000!=9)){Say(r,n,u8"全体队员须在今天通过九层魔塔第九层，且尚未完成魔塔秘境或领取魔塔奖励。");return;}
  if(m->GetLevel()<a.minLevel||m->GetLevel()>a.maxLevel){Say(r,n,std::string(Text(a.name))+Text(u8"要求全体队员等级为")+std::to_string(a.minLevel)+"-"+std::to_string(a.maxLevel)+Text(u8"级。"));return;}
  if(m->GetVariable(a.claim)==Stamp()){Say(r,n,u8"队伍中有人已领取该活动今日奖励，请下次开放再来。");return;}
  if(a.once&&m->GetVariable(a.join)==Stamp()){Say(r,n,u8"队伍中有人今天已经挑战过蜘蛛长廊，每人每日仅可进入一次。");return;}
  if(!CanPay(m,a,payment)){Say(r,n,payment==0?u8"队伍中有人金币不足，进入需要每人5万金币。":u8"队伍中有人灵符不足，进入需要每人2个灵符。");return;}
  request.members.push_back({id,m->GetSessionID()});
 }
 if(request.members.size()!=size_t(team->GetMemberCount())){Say(r,n,u8"队伍人数已变化，请重新确认。");return;}
 requests.emplace(r->GetObjID(),std::move(request));if(!Jump(r,index,difficulty)){requests.erase(r->GetObjID());Say(r,n,u8"暂时无法开启挑战，请稍后再试（未扣除费用）。");}
}
void Claim(CRole* r,CNpc* n,int index,int choice){
 if(!Ready(r)){Say(r,n,u8"请结束施法、交易或摆摊后再领奖。");return;}Fresh(r,index);const auto& a=Activities[index];
 if(r->GetVariable(a.join)!=Stamp()||!Eligible(index,r->GetVariable(a.complete))){Say(r,n,index==3?u8"守住城主并击败全部敌人后方可领奖。":u8"今日尚未通过该活动的第一层／波，无法领取奖励。");return;}
 if(r->GetVariable(a.claim)==Stamp()){Say(r,n,u8"该活动今日奖励已领取，请下次开放再来。");return;}
 // Keep the already delivered modern baseline. No empty old-version 940xx boxes
 // or unproven probability tables are manufactured for higher difficulty.
 auto* bag=r->GetItemBag();if(bag->GetMoney(MONEYTYPE_01)>MAX_MONEY-Silver){Say(r,n,u8"银币已接近上限，请整理后再领奖。");return;}
 const int item=Choices[choice];const auto result=bag->AddItem(item,1,ITEMLOG_QUEST_REWARD,Keeper,TRUE);if(result!=errSuccess){r->ErrorCodeNotify(result,0,0);return;}
 const auto money=bag->AddMoney(MONEYTYPE_01,Silver,MONEYLOG_QUEST_REWARD,Keeper);if(money!=errSuccess){bag->DeleteItemId(item,1,ITEMLOG_QUEST_REWARD,FALSE,Keeper);r->ErrorCodeNotify(money,0,0);return;}
 r->AddExp(Experience,FALSE,FALSE);r->SetVariable(a.claim,Stamp());
 const int mask=BrotherReceipt(r),bit=BrotherBit(index);
 if(mask&bit){
    r->SetVariable(BrotherClaimSlot,Day()*16+(mask&~bit));
    cqyh::brother::Award(r,50);
 }
 if(r->GetVariable(Milestone)<1)r->SetVariable(Milestone,1);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);Say(r,n,u8"领取成功：80万经验、13000银币及所选绑定奖励已到账。");
}
}
#include "ws_cliff_skills.inc"
#include "ws_boss_fields.inc"
void Prepare(CCharacter* c,CSpellInstance* spell){
 if(c->GetObjType()!=otNpc||!c->GetScene()||spell->GetExParam()->m_nX[3]==FieldMark)return;
 cliff::Prepare(c,spell);
 boss_fields::Prepare(c,spell);
 auto p=runs.find(Key(c->GetScene()));if(p==runs.end())return;auto& run=p->second;
 if(!run.alive.contains(c->GetObjID())&&!run.traps.contains(c->GetObjID()))return;
 const auto id=spell->GetID();
 switch(id){
 case 4200:case 4202:case 4203:case 3811:case 3812:case 3816:case 3991:case 4115:case 3996:
 case 3850:case 3855:case 3854:case 6067:case 3882:
  spell->SetAttr(satOnCast,105);break;
 case 3844:case 3845:case 3814:case 3878:case 5501:case 5504:case 5506:case 5507:case 5500:case 3904:case 4333:
  spell->SetAttr(satOnCast,103);
  if(id==3844||id==3845)spell->SetAttr(satMaxTargetCount,3);
  break;
 case 1433:
  // 3513's monster variant does not consume a warrior's equipment/marker.
  spell->SetAttr(satOnPrepare,0);spell->SetAttr(satOnCast,103);
  spell->SetAttr(satBeforeEffect,0);spell->SetAttr(satAfterEffect,0);spell->SetAttr(satMaxTargetCount,2);break;
 case 3846:case 5508:case 5509:case 3906:case 3908:
  spell->SetAttr(satOnCast,0);break;
 }
}
void Committed(CCharacter* c,CSpellInstance* spell){
 if(c->GetObjType()!=otNpc||!c->GetScene()||spell->GetExParam()->m_nX[3]==FieldMark)return;
 cliff::Committed(c,spell);
 boss_fields::Committed(c,spell);
 const int id=spell->GetID();
 if(id!=3846&&id!=5508&&id!=5509&&id!=5506&&id!=3906&&id!=3908)return;
 auto p=runs.find(Key(c->GetScene()));if(p==runs.end())return;auto& run=p->second;
 if(!run.started||run.finished||(!run.alive.contains(c->GetObjID())&&!run.traps.contains(c->GetObjID())))return;
 auto* n=static_cast<CNpc*>(c);auto& w=CGameWorld::GetInstance();
 const int dir=spell->GetScanner().GetDirection();
 if(id==5508){
  for(int j=0;j<8;++j)Ground(run,n,spell,n,55081,100,100,6500,1,55080,(dir+j*MAX_DIRECTION_COUNT/8)%MAX_DIRECTION_COUNT);
  return;
 }
 for(const auto& t:run.members){
  auto* r=w.FindValidRole(t.id);
  if(!Same(r,t)||r->IsDead()||r->GetScene()!=n->GetScene()||!Near(n,r,id==3846?15:24))continue;
  if(id==3846)Ground(run,n,spell,r,38460,1200,0,1500,1,38461,dir);
  if(id==5506)Ground(run,n,spell,r,55080,820,0,850,1,55061,dir);
  if(id==3908)Ground(run,n,spell,r,39080,2000,1500,30000,1,39083,dir);
  if(r->GetObjID()!=spell->GetScanner().GetLockedTarget())continue;
  if(id==5509)Ground(run,n,spell,r,55090,500,500,5000,4,55090,dir);
  if(id==3906)Ground(run,n,spell,n,39060,500,500,5000,2,3906,dir);
 }
}
void Damage(CCharacter* c,CCharacter* t,int spell,int attack,INT32& hp){
 if(hp>=0||!t->GetScene()||t->GetScene()!=c->GetScene())return;
 cliff::Damage(c,t,spell,hp);
 boss_fields::Damage(c,t,spell,attack,hp);
 const int index=ActivityIndex(t->GetScene()->GetSceneTempID());if(index<0)return;
 auto p=runs.find(Key(t->GetScene()));if(p==runs.end()||!p->second.started||p->second.finished)return;
 auto& run=p->second;
 if(run.admitted.contains(t->GetObjID())&&(run.alive.contains(c->GetObjID())||run.traps.contains(c->GetObjID()))){
  if(spell==4200&&g_Random(10000)<200)Aura(t,49160,3000,1,c);
  int pct=100;
  if(spell==3878)pct=150;
  if(spell==1433)pct=300;
  if(spell==55061||spell==55080||spell==55090)pct=70;
  if(spell==5501)pct=20;
  if(spell==5506)pct=10;
  if(spell==3906)pct=50;
  if(auto* a=t->GetFirstAura(2571))pct=pct*(100-5*a->GetStackCount())/100;
  hp=INT32((std::max)(INT64(-2147483647),INT64(hp)*pct/100));
 }
 if(!run.alive.contains(t->GetObjID())||t->GetObjType()!=otNpc)return;
 const bool physical=attack==spatPhy;
 const bool magic=attack==spatMag||attack==spatTao;
 if(!physical&&!magic)return;
 const int armor=physical?38470:38430;
 if(t->GetFirstAura(armor)){
  hp/=2;
  const int broken=armor+1,cap=physical?25:30;
  int count=1;
  if(auto* old=t->GetFirstAura(broken)){count+=old->GetStackCount();t->RemoveAura(old,TRUE);}
  if(count>=cap){if(auto* old=t->GetFirstAura(armor))t->RemoveAura(old,TRUE);Aura(t,armor,360000);}
  else Aura(t,broken,60000,count);
 }
 if(t->GetFirstAura(physical?38540:38541)){
  hp/=2;Aura(t,physical?38542:38543,1000);
 }
}


const char* InteractionText(CRole* r,CNpc* n,std::string& s){
 if(IsKeeper(r,n)){
  s=Text(u8"由队长带领同伴挑战，每位队员进入需5万金币或2个灵符；九层魔塔、魔龙幻境只收取当日首次费用。各活动每日奖励各领取一次。<#SO:84100>蜘蛛长廊（周一、周五）<#SO/><#SO:84200>屠魔大厅（周二、周六）<#SO/><#SO:84300>九层魔塔（周四、周日）<#SO/><#SO:84400>魔龙幻境（周三）<#SO/>");return s.c_str();
 }
 if(!r||!n||!r->GetScene()||r->GetScene()!=n->GetScene())return nullptr;
 auto i=runs.find(Key(r->GetScene()));if(i==runs.end()||i->second.activity!=3||!i->second.admitted.contains(r->GetObjID()))return nullptr;
 for(int k=0;k<3;++k)if(i->second.runes[k]==n->GetObjID()){
  const char8_t* tooltip[]{u8"城主周围连续爆裂10秒。",u8"禁锢当前入侵怪物10秒。",u8"为城主恢复2000点体力。"};
  s=std::string(Text(tooltip[k]))+"<#SO:"+std::to_string(84990+k)+">"+Text(u8"激活")+Text(runeNames[k])+"<#SO/>";return s.c_str();
 }
 if(i->second.rune!=n->GetObjID())return nullptr;
 s=Text(u8"激活守护符文后，城主10秒内免受伤害；整场仅可使用一次。<#SO:84999>激活守护符文<#SO/>");return s.c_str();
}
bool SelectOption(CRole* r,CNpc* n,int option,int& result){
 if(option>=84990&&option<=84992&&r&&n&&r->GetScene())return UseRune(r,n,option-84990,result);
 if(option==84999&&r&&n&&r->GetScene()){
  auto i=runs.find(Key(r->GetScene()));if(i==runs.end()||i->second.rune!=n->GetObjID()||!i->second.admitted.contains(r->GetObjID()))return false;auto& run=i->second;
  result=r->CanInteract(n);if(result!=errSuccess)return true;if(!run.started||run.finished||run.shieldUsed){Say(r,n,u8"守护符文当前不可使用，整场只可激活一次。");return true;}
  auto* d=CGameWorld::GetInstance().FindNpc(run.defender);if(!d||d->IsDead())return true;run.shieldUsed=true;run.shieldUntil=CGameWorld::GetInstance().GetGameFrame()+10*GAME_FPS;d->IncControlCount(cclInvincible);Aura(d,2231,10000);Aura(d,25350,10000);run.rune=0;n->DeleteSelf();Notify(run,Text(u8"守护符文已激活，城主获得10秒保护。"));return true;
 }
 if(!IsKeeper(r,n))return false;
 // Keep old v103 option IDs usable for already-open NPC dialogs.
 if(option>=84001&&option<=84005){result=r->CanInteract(n);if(result!=errSuccess)return true;if(option==84001){Begin(r,n,0,0,0);return true;}else if(option==84002)option=84140;else {Claim(r,n,0,option-84003);return true;}}
 int index=(option-84100)/100,sub=(option-84100)%100;if(index<0||index>=5||sub<0||sub>43)return false;
 result=r->CanInteract(n);if(result!=errSuccess)return true;const auto& a=Activities[index];const int base=84100+index*100;
 if(index==4){
  if(sub==0)Say(r,n,u8"魔塔秘境仅有一层，限时5分钟。今日通过九层且尚未领奖的原活动参与者可免费挑战神武之囚和秘法之囚。秘境与九层魔塔共用一次领奖机会。<#SO:84511>进入魔塔秘境<#SO/><#SO:84340>领取魔塔奖励<#SO/>");
  else if(sub==11)Begin(r,n,index,0,0);
  return true;
 }
 if(sub==0){
  std::string text=std::string(Text(a.name))+Text(u8"：全员等级")+std::to_string(a.minLevel)+"-"+std::to_string(a.maxLevel)+Text(u8"，人数")+std::to_string(a.minPeople)+"-"+std::to_string(a.maxPeople)+Text(u8"。每人5万金币或2灵符。<#SO:")+std::to_string(base+10)+Text(u8">标准难度<#SO/>");
  for(int difficulty=1;difficulty<=2;++difficulty){
   text+=Text(u8"<#SO:")+std::to_string(base+10*(difficulty+1))+">"+Text(Mode(index,difficulty))+" ("+std::to_string(Minutes(index,difficulty))+Text(u8"分钟)<#SO/>");
  }
  if(index==2)text+=Text(u8"<#SO:84500>挑战魔塔秘境（通关九层后，5分钟）<#SO/>");
  text+=Text(u8"<#SO:")+std::to_string(base+40)+Text(u8">领取今日奖励<#SO/>");Say(r,n,text);
 }else if(sub==10||sub==20||sub==30){
  
  Say(r,n,std::string(Text(a.name))+Text(Mode(index,sub/10-1))+Text(u8"：全体队员到齐后才扣费并开始。<#SO:")+std::to_string(base+sub+1)+Text(u8">每人5万金币进入<#SO/><#SO:")+std::to_string(base+sub+2)+Text(u8">每人2个灵符进入<#SO/>"));
 }else if(sub==11||sub==12||sub==21||sub==22||sub==31||sub==32){Begin(r,n,index,sub/10-1,sub%10-1);}
 else if(sub==40){Fresh(r,index);const int score=r->GetVariable(a.complete);if(!Eligible(index,score)){Say(r,n,index==3?u8"守住城主并击败全部敌人后方可领奖。":u8"今日还没有可领奖的挑战记录。");return true;}
  Say(r,n,std::string(Text(a.name))+Text(u8"今日最佳：")+(score==4010?std::string(Text(u8"魔塔秘境已完成，第1")):Text(Mode(index,score/1000-1))+std::to_string(score%1000))+Text(u8"层／波。当前统一基础奖励为80万经验、13000银币，以下绑定奖励任选一项，各活动每日限领一次。<#SO:")+std::to_string(base+41)+Text(u8">屠魔之礼（屠魔令20、镇魔秘药1）<#SO/><#SO:")+std::to_string(base+42)+Text(u8">天材之礼（本职业铭文石1）<#SO/><#SO:")+std::to_string(base+43)+Text(u8">极品之礼（初级淬灵精华2）<#SO/>"));}
 else if(sub>=41&&sub<=43)Claim(r,n,index,sub-41);
 return true;
}
void RoleEntered(CRole* r,CScene* s){
 const int index=ActivityIndex(s->GetSceneTempID());if(index<0)return;auto& w=CGameWorld::GetInstance();const auto now=w.GetGameFrame();
 // CRole::JumpTo (same-map floor progression) removes/adds the role to this
 // scene and calls this hook again. It is not a fresh, unauthorised admission.
 if(auto existing=runs.find(Key(s));existing!=runs.end()&&existing->second.day==Day()&&existing->second.team==r->GetTeamID()&&existing->second.admitted.contains(r->GetObjID())&&
    std::any_of(existing->second.members.begin(),existing->second.members.end(),[r](const Ticket& t){return Same(r,t);}))return;
 if(auto ticket=admissions.extract(r->GetObjID());!ticket.empty()){
  const auto& a=ticket.mapped();auto run=runs.find(Key(s));if(a.expires>now&&a.instance==Key(s)&&Same(r,a.ticket)&&r->GetTeamID()==a.team&&run!=runs.end()&&run->second.day==Day())run->second.admitted.insert(r->GetObjID());else r->JumpToReturnPos();return;
 }
 auto pending=requests.extract(r->GetObjID());if(pending.empty()){r->JumpToReturnPos();return;}const auto& p=pending.mapped();auto* team=w.FindTeam(p.team);
 auto abort=[r,s](){if(!runs.contains(Key(s)))s->Close(1);r->Say(r->GetObjID(),cltTvShow,Text(u8"挑战开启失败：队伍或副本状态已变化，未扣费，正在返回原处。"));r->JumpToReturnPos();};
 if(p.day!=Day()||p.activity!=index||p.expires<=now||!team||team->GetLeaderID()!=r->GetObjID()||r->GetTeamID()!=p.team||team->GetMemberCount()!=int(p.members.size())||runs.contains(Key(s))){abort();return;}
 for(const auto& t:p.members){auto* m=w.FindValidRole(t.id);if(!Same(m,t)||m->GetTeamID()!=p.team||(m!=r&&(!Ready(m)||(!m->GetScene()||Key(m->GetScene())!=p.source)))){abort();return;}}
 Run run{};run.team=p.team;run.day=p.day;run.activity=index;run.difficulty=p.difficulty;run.payment=p.payment;run.expires=now+(Minutes(index,p.difficulty)*60+25)*GAME_FPS;run.joinUntil=now+25*GAME_FPS;run.members=p.members;run.admitted.insert(r->GetObjID());runs.emplace(Key(s),std::move(run));
 // Bind Manage's jump request to the same instance as the admission ticket.
 // A different current team instance must reject the request at the source.
 for(const auto& t:p.members)if(t.id!=r->GetObjID()){
  auto* m=w.FindValidRole(t.id);
  admissions.insert_or_assign(t.id,Admission{t,p.team,Key(s),now+25*GAME_FPS});
  if(!Jump(m,index,p.difficulty,s->GetSceneID()))admissions.erase(t.id);
 }
}
void SceneTick(CScene* s){
 cliff::Tick(s);
 boss_fields::Tick(s);
 const int index=ActivityIndex(s->GetSceneTempID());auto& w=CGameWorld::GetInstance();const auto now=w.GetGameFrame();if(index<0)return;
 if(auto p=runs.find(Key(s));p!=runs.end())EffectTick(s,p->second,now);
 if((s->GetSceneID()+now)%GAME_FPS)return;
 std::erase_if(admissions,[now](const auto& e){return e.second.expires<=now;});auto found=runs.find(Key(s));
 auto check=[&](CRole* role)->BOOL{const bool accepted=found!=runs.end()&&found->second.admitted.contains(role->GetObjID())&&std::any_of(found->second.members.begin(),found->second.members.end(),[role](const Ticket& t){return Same(role,t);});if(role->GetState()==rsPlaying&&!accepted)role->JumpToReturnPos();return TRUE;};s->TraverseRole(check);
 if(found==runs.end())return;auto& run=found->second;if(run.finished)return;
 if(run.day!=Day()||now>=run.expires||(now>=run.joinUntil&&!AllHere(s,run))){Fail(s,run,u8"挑战时间结束或队伍成员已离开，正在返回；已经完成的层／波记录保留至当日24点。");return;}
 if(!run.started){
  if(!AllHere(s,run))return;
  for(const auto& t:run.members)if(!Ready(w.FindValidRole(t.id))){Fail(s,run,u8"队员当前状态无法开始挑战，未扣除费用。");return;}
  if(index==3){const auto* e=EncounterFor(index,0,1);auto* d=s->SpawnNpc(7004,INT64(e->x)*POINT_PER_CM,INT64(e->y)*POINT_PER_CM,INT64(e->z)*POINT_PER_CM,0,0,nullptr);if(!d){Fail(s,run,u8"城主未能到达，挑战中止。");return;}run.defender=d->GetObjID();auto* rune=s->SpawnNpc(7006,INT64(e->x+256)*POINT_PER_CM,INT64(e->y)*POINT_PER_CM,INT64(e->z)*POINT_PER_CM,0,0,nullptr);if(!rune){Fail(s,run,u8"守护符文未能生成，本次未扣费。");return;}run.rune=rune->GetObjID();}
  if(!SpawnStage(s,run)){Fail(s,run,u8"本次怪物未能完整刷新，挑战中止，未扣除费用。");return;}
  if(!PayAll(run)){Fail(s,run,u8"队员费用不足，挑战未开始。");return;}
  if(index==2||index==4)for(const auto& t:run.members){
   auto* member=w.FindValidRole(t.id);
   const int ms=Minutes(index,run.difficulty)*60000;
   Aura(member,2563,ms);Aura(member,2571,ms,index==2?int(run.members.size()):1);
  }
  run.started=true;run.expires=now+Minutes(index,run.difficulty)*60*GAME_FPS;return;
 }
 if(index==3){auto* d=w.FindNpc(run.defender);if(!d||d->IsDead()||d->GetScene()!=s){Fail(s,run,u8"城主已被击败，守城失败。请重新挑战。");return;}if(run.difficulty&&run.stage+1==Stages(index,run.difficulty)){
   for(auto id:run.alive){
    auto* ghost=w.FindNpc(id);
    if(!ghost||ghost->IsDead()||ghost->GetScene()!=s||!ghost->GetNpcData()||ghost->GetNpcData()->nTemplateID!=1231)continue;
    const auto dx=(ghost->GetX()-d->GetX())/POINT_PER_CM,dy=(ghost->GetY()-d->GetY())/POINT_PER_CM;
    if(dx*dx+dy*dy<=128*128&&now>=run.shieldUntil){Fail(s,run,u8"梦魇鬼将已接近城主，守城失败。");return;}
   }
  }
  if(run.shieldUntil&&now>=run.shieldUntil){d->DecControlCount(cclInvincible);run.shieldUntil=0;}}
 if((index==2||index==3)&&now>=run.nextBoss&&!run.next){
  run.nextBoss=now+2*GAME_FPS;
  auto ids=run.alive;
  for(auto id:ids){
   auto* n=w.FindNpc(id);
   if(!n||n->IsDead()||n->IsCasting()||n->GetScene()!=s||!n->GetNpcData()||!n->GetAIProcessor())continue;
   int spell=0;const int tpl=n->GetNpcData()->nTemplateID;
   if(tpl==3514){if(g_Random(10000)<1000)spell=5508;else if(g_Random(10000)<800)spell=5509;else if(g_Random(10000)<1000)spell=5501;else if(g_Random(10000)<5000)spell=5504;}
   if(tpl==3517&&now-run.waveStarted>=10*GAME_FPS&&!run.summoned.contains(id))spell=3908;
   if(tpl==1231&&now-run.waveStarted>=2*GAME_FPS&&!run.summoned.contains(id))spell=4333;
   if(!spell)continue;
   auto* target=w.FindValidCharacter(n->GetAIProcessor()->GetTargetID());
   auto* skill=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(spell,0,0);
   if(skill&&target&&target->GetScene()==s&&n->CastSpell(skill,target,target->GetX(),target->GetY(),target->GetZ())==errSuccess)run.summoned.insert(id);
  }
 }
 if(index==2)TrapCycle(s,run,now);
 if(index==2&&!run.next&&!run.alive.empty()&&run.nextTower&&now>=run.nextTower){if(!FixedTowerCycle(s,run,now)){Fail(s,run,u8"固定火塔机关未能完整生成，挑战已停止，本次已完成层数保留。");return;}}
 if(run.next&&now>=run.next){if(!SpawnStage(s,run))Fail(s,run,u8"下一层／波怪物未能完整刷新，挑战中止，不计通关。");return;}
 // Standard dragon waves may overlap after 90 seconds. Every outstanding
 // admitted-wave monster must still die before the final success is recorded.
 if(index==3&&!run.next&&!run.alive.empty()&&run.stage+1<Stages(index,run.difficulty)-(run.difficulty?1:0)&&now-run.waveStarted>=90*GAME_FPS){++run.stage;if(!SpawnStage(s,run))Fail(s,run,u8"下一波怪物刷新失败，挑战中止。");}
}
void SceneRemoved(CScene* s){if(s)cliff::areas.erase(Key(s));if(s)boss_fields::areas.erase(Key(s));if(s&&ActivityIndex(s->GetSceneTempID())>=0){const auto key=Key(s);if(auto run=runs.find(key);run!=runs.end()){ClearFixedTowers(s,run->second);EndEffects(s,run->second);}runs.erase(key);std::erase_if(admissions,[key](const auto& e){return e.second.instance==key;});}}
void NpcDied(CNpc* n,CRole* killer,int deathCause){
 cliff::Dead(n);
 boss_fields::Dead(n);
 if(!n||!n->GetScene()||deathCause==cdrSuicide)return;auto* s=n->GetScene();auto i=runs.find(Key(s));if(i==runs.end()||i->second.finished)return;auto& run=i->second;
 if(n->GetObjID()==run.defender){Fail(s,run,u8"城主已被击败，守城失败。");return;}
 if(!run.started||run.day!=Day()||CGameWorld::GetInstance().GetGameFrame()>=run.expires||!killer||!AllHere(s,run)||!n->IsDead()||n->GetHp()>0||n->GetHostID()!=0||n->IsPet()||n->IsSummoned()||!run.alive.contains(n->GetObjID()))return;
 const bool member=std::any_of(run.members.begin(),run.members.end(),[killer](const Ticket& t){return Same(killer,t);});if(!member||killer->GetTeamID()!=run.team||killer->GetScene()!=s)return;
 if(run.activity==3&&n->GetNpcData()&&n->GetNpcData()->nTemplateID==1233)DropRune(s,run,killer);
 run.bound.erase(n->GetObjID());
 run.alive.erase(n->GetObjID());if(!run.alive.empty())return;if(run.activity==2)ClearFixedTowers(s,run);++run.stage;
 if(run.activity==3){
  auto* defender=CGameWorld::GetInstance().FindNpc(run.defender);
  if(!defender||defender->GetScene()!=s||defender->IsDead()||defender->GetHp()<=0){Fail(s,run,u8"城主已被击败，守城失败。");return;}
  if(run.stage==Stages(run.activity,run.difficulty))Record(run);
 }else Record(run);
 if(run.stage>=Stages(run.activity,run.difficulty)){EndEffects(s,run);run.finished=true;Notify(run,std::string(Text(Activities[run.activity].name))+Text(u8"全部挑战完成！返回镇魔统领可领取今日奖励。"));s->Close(120*GAME_FPS);}
 else {run.next=CGameWorld::GetInstance().GetGameFrame()+10*GAME_FPS;Notify(run,std::string(Text(Activities[run.activity].name))+Text(u8"本层／波完成，10秒后进入下一层／波。"));}
}
}
