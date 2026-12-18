#include "stdafx.h"
#include "message_handler.h"
#include "ws_achievement_conditions.h"
#include "ws_talent_runtime.h"
#include "role.h"
#include "item_bag.h"
#include "quest_list.h"
#include "spell_config.h"
#include "spell_bullet.h"
#include "game_world.h"
#include "npc.h"
#include "npc_data.h"
#include "ws_zhenmo_policy.h"
#include "equipment_extra.h"
#include "ws_appearance_runtime.h"
#include "excellent_effects.h"
using cqyh::talent::Result;
namespace {
int Family(int cls){constexpr int family[7]={0,1,3,4,2,5,1};return cls>=0&&cls<7?family[cls]:-1;}
int ClassIndex(int cls){return cls==clsSorcerer?clsMage:cls>=0&&cls<6?cls:-1;}
int ChargeRoot(int cls){constexpr int ids[7]={26430,26434,26437,26440,26443,26446,26434};return cls>=0&&cls<7?ids[cls]:0;}
void Remove(CRole* role,int id){if(auto* aura=role->GetFirstAura(id))role->RemoveAura(aura,FALSE);}
bool Append(CRole* role,int id,int milliseconds=0,int stacks=1){auto* info=CSpellConfig::GetInstance().FindAuraTemplate(id);return info&&role->AppendAura(info,role,role->GetObjID(),nullptr,milliseconds?CONVERT_TIME(milliseconds):0,stacks,0,0);}
}
bool CWsTalent::Has(CRole* role,int buff)const{
 if(!role||role->GetClass()<0||role->GetClass()>=7)return false;
 for(int i=0;i<7;++i){const auto& s=state_.Get(i);if(s.seal>=0&&state_.Ready(i,role->GetLevel())==Result::Ok&&cqyh::talent::State::SealAt(role->GetClass(),i,s.seal).buff==buff)return true;}return false;
}
cqyh::talent::ExtendedStats CWsTalent::Extended(CRole* role)const{
 auto result=role?cqyh::talent::ExtendedStats::Selected(state_,role->GetClass(),role->GetLevel()):cqyh::talent::ExtendedStats{};
 if(role&&!role->IsDead()&&Has(role,27212)){auto* aura=role->GetFirstAura(27213);if(aura&&!aura->NeedRemove()){
  result.values[static_cast<unsigned>(cqyh::talent::ExtendedAttribute::PhysicalResistance)]+=cqyh::talent::zhenmo::StarResistance;
  result.values[static_cast<unsigned>(cqyh::talent::ExtendedAttribute::MagicalResistance)]+=cqyh::talent::zhenmo::StarResistance;
 }}
 if(role){
  const int wire[4]{85,86,87,88};
  const cqyh::talent::ExtendedAttribute keys[4]{cqyh::talent::ExtendedAttribute::PhysicalResistance,cqyh::talent::ExtendedAttribute::MagicalResistance,cqyh::talent::ExtendedAttribute::PhysicalRecovery,cqyh::talent::ExtendedAttribute::MagicalRecovery};
  for(int i=0;i<4;++i){auto& value=result.values[static_cast<unsigned>(keys[i])];INT64 total=INT64(value)+cqyh::equipment_extra::Value(role,wire[i]);
   if(i>=2)total+=cqyh::appearance::PanelBonus(role,wire[i]);
   if(i<2){total+=cqyh::excellent::ResistancePoints(role,i==0);total=total*(RATE_MAX+cqyh::excellent::ResistanceRate(role,i==0))/RATE_MAX;}
   value=int((std::clamp)(total,INT64(0),INT64(INT_MAX)));
  }
 }return result;
}
std::array<int,8> CWsTalent::DisplayAttributes(CRole* role)const{
 std::array<int,8> out{};if(!role)return out;const auto extended=Extended(role);
 for(int i=0;i<5;++i)out[i]=extended.values[i+1];
 // Current Shipping:106/107 are plain integer bounds;108 formats basis points
 // as value*0.01 followed by percent. Derive the latter from real BossDamage.
 out[5]=0;out[6]=cqyh::talent::zhenmo::OrdinaryMaximum(state_.NormalMonsterMaximum(role->GetLevel()),Has(role,27210));
 out[7]=cqyh::talent::zhenmo::BossDamage(RATE_MAX,Has(role,27211))-RATE_MAX;
 return out;
}
int CWsTalent::PotionRate(CRole* role,bool instant)const{int family=ClassIndex(role?role->GetClass():-1);return family<0?0:Has(role,(instant?26390:26380)+family)?(instant?1000:3000):0;}
bool CWsTalent::FreeMana(CRole* role)const{
 if(!Has(role,26300))return false;const int roll=g_Random(10000);const bool free=roll<2500;
 if(std::strncmp(role->GetUserName(),"wsflow_",7)==0)INF("WS talent mana role=%u roll=%d free=%d",role->GetObjID(),roll,int(free));
 return free;
}
bool CWsTalent::Consume(CRole* role,int item,int count){
 if(!role||item<=0||count<=0||count>32767)return false;auto* bag=role->GetItemBag();
 if(!bag||bag->GetItemCount(item,FALSE)<count)return false;
 return bag->DeleteItemId(item,INT16(count),ITEMLOG_SCRIPT,FALSE,0)==errSuccess;
}
void CWsTalent::Refresh(CRole* role){
 if(!role)return;
 // Reuse only the statically unused tail of the existing cache; no role layout
 // or save format changes.119 is ready marker,120..127 cache the8 wire fields.
 constexpr int readyIndex=119,displayBegin=120;
 static_assert(catTotal<=readyIndex,"native attributes overlap the display cache");
 std::array<int,128> next{};
 state_.Attributes(role->GetClass(),role->GetLevel(),[&](int attr,int n){if(attr>catDefault&&attr<catTotal)next[attr]+=n;});
 // Permanent HP seals are not death-removable in the reference. Preserve their
 // maximum through resurrection; only temporary/life-conversion effects stop.
 next[catMaxHp]+=Extended(role).Get(cqyh::talent::ExtendedAttribute::Hp);
 if(!role->IsDead()){
  const int family=ClassIndex(role->GetClass());const int main=cqyh::talent::MainAttackAttribute(role->GetClass());
  if(family>=0&&Has(role,26308+Family(role->GetClass())))for(int i=0;i<5;++i)if(role->GetFirstAura(26450+family*5+i)){next[main]+=i+1;break;}
  if(family>=0&&Has(role,26400+family)){
   const INT64 predicted=role->GetAttr(main)+INT64(next[main]-applied_[main])*(RATE_MAX+role->GetAttrList().GetAttrB(main))/RATE_MAX;
   next[catMaxHp]+=INT32((std::max)(INT64(0),predicted)*(role->GetClass()==clsMage||role->GetClass()==clsSorcerer||role->GetClass()==clsTaoist?2:4)/10);
  }
 }
 const auto display=DisplayAttributes(role);
 const bool displayReady=!role->IsLoading()&&role->GetScene()!=nullptr&&role->GetSessionID()!=0;
 const bool displayChanged=displayReady&&(!applied_[readyIndex]||!std::equal(display.begin(),display.end(),applied_.begin()+displayBegin));
 next[readyIndex]=displayReady?applied_[readyIndex]:0;std::copy(display.begin(),display.end(),next.begin()+displayBegin);
 for(int attr=catDefault+1;attr<catTotal;++attr)if(next[attr]!=applied_[attr])role->GetAttrList().AddAttrA(role,attr,next[attr]-applied_[attr]);
 applied_=next;
 if(role->GetHp()>role->GetAttr(catMaxHp))role->SetHp(role->GetAttr(catMaxHp));
 if(role->GetMp()>role->GetAttr(catMaxMp))role->ChangeMp(role->GetAttr(catMaxMp)-role->GetMp());
 if(displayChanged)applied_[readyIndex]=CCliMessageHandler::GetInstance().DoTalentAttributes(role)?1:0;
}
void CWsTalent::ClearSlot(CRole* role,int slot){
 int family=ClassIndex(role->GetClass());if(family<0)return;
 // Selecting another seal removes its positive children, not independently
 // running cooldowns. Otherwise free switching would bypass5s/180s/3s gates.
 if(slot==1){Remove(role,26315+family);for(int i=0;i<5;++i)Remove(role,26450+family*5+i);}
 if(slot==2){int root=ChargeRoot(role->GetClass());Remove(role,root+1);Remove(role,root+2);}
 if(slot==6)Remove(role,27213); // Preserve independent27214 cooldown across switching.
 if(slot==3){for(int id=26411;id<=26416;++id)Remove(role,id);}
}
void CWsTalent::Tick(CRole* role){
 if(!role)return;auto now=CGameWorld::GetInstance().GetGameTick();if(now<nextTick_){Refresh(role);return;}nextTick_=now+500;
 if(!role->IsDead())for(int slot=0;slot<7;++slot){const auto& s=state_.Get(slot);if(s.seal<0||state_.Ready(slot,role->GetLevel())!=Result::Ok)continue;int id=cqyh::talent::State::SealAt(role->GetClass(),slot,s.seal).buff;
  if(id>=26301&&id<=26306&&role->GetFirstAura(26307))continue;
  if(!role->GetFirstAura(id))Append(role,id);
 }
 Refresh(role);
}
bool CWsTalent::Activate(CRole* role,int quest){
 if(!role||quest<2041||quest>2047||!role->GetQuestList().IsQuestCompleted(quest))return false;
 if(state_.Activate(quest,role->GetLevel())!=Result::Ok)return false;Refresh(role);return true;
}
void CWsTalent::RestoreCompletedQuests(CRole* role){
 if(!role)return;for(int quest=2041;quest<=2047;++quest)Activate(role,quest);Refresh(role);
 // Recreate the selected effect after loading its authoritative progression.
 for(int slot=0;slot<7;++slot){auto seal=state_.Get(slot).seal;if(seal>=0)Handle(role,259,slot,seal);}
}
Result CWsTalent::Handle(CRole* role,int message,int slot,int parameter){
 if(!role)return Result::Locked;auto consume=[&](int item,int count){return Consume(role,item,count);};Result result=Result::InvalidSlot;
 if(role->GetMoveState()==CMS_STALL||role->GetTrade()->IsTrading())return Result::Locked;
 if(message==257)result=state_.Inject(slot,role->GetLevel(),g_Random(10000),consume);
 else if(message==258)result=state_.Upgrade(slot,role->GetLevel(),consume);
 else if(message==259){
  auto candidate=state_;result=candidate.Select(slot,role->GetLevel(),role->GetClass(),parameter);if(result!=Result::Ok)return result;
  int newID=cqyh::talent::State::SealAt(role->GetClass(),slot,parameter).buff;auto* data=CSpellConfig::GetInstance().FindAuraTemplate(newID);
  // Until the complete corresponding modifier chain exists, reject selection
  // without deleting the old effect or committing a decorative-only state.
  if(!data)return Result::Locked;
  auto old=state_.Get(slot).seal;auto* present=role->GetFirstAura(newID);
  if(!present&&!role->AppendAura(data,role,role->GetObjID(),nullptr,0,1,0,0))return Result::Locked;
  if(old!=parameter)ClearSlot(role,slot);
  if(old>=0&&old!=parameter)if(auto* aura=role->GetFirstAura(cqyh::talent::State::SealAt(role->GetClass(),slot,old).buff))role->RemoveAura(aura,FALSE);
  state_=candidate;
 }
 if(result==Result::Ok){
  if(message==257)cqyh::achievement::RecordCount(role,cqyh::achievement::TalentInjections);
  Refresh(role);
 }
 return result;
}
void CWsTalent::Outgoing(CRole* role,CBullet* bullet){
 if(!role||!bullet||cqyh::excellent::IsCopy(bullet)||bullet->GetBulletType()!=betDamage||bullet->GetEffectValue()<0||role->IsDead())return;auto* target=bullet->GetTarget();if(!target||target->IsDead())return;int family=Family(role->GetClass());if(family<0)return;
 const INT64 before=bullet->GetEffectValue();INT64 value=before;
 // Player-supplied new-client definition: ordinary includes elite/rare, not bosses/pets.
 auto* targetNpc=target->GetObjType()==otNpc?static_cast<CNpc*>(target):nullptr;
 const bool ordinary=targetNpc&&cqyh::talent::zhenmo::Ordinary(true,targetNpc->GetPetType()!=0,targetNpc->GetNpcData()->bProfit,targetNpc->GetNpcData()->nQuality);
 const bool boss=targetNpc&&cqyh::talent::zhenmo::Boss(true,targetNpc->GetPetType()!=0,targetNpc->GetNpcData()->nQuality);
 const int monsterMax=cqyh::talent::zhenmo::OrdinaryMaximum(state_.NormalMonsterMaximum(role->GetLevel()),Has(role,27210));
 if(ordinary&&monsterMax>0)value+=g_Random(monsterMax+1);
 int holy=Extended(role).Get(cqyh::talent::ExtendedAttribute::HolyMaximum);
 if(holy>0)value+=cqyh::talent::HolyComponent(g_Random(holy+1),holy,bullet->GetSpellAttr(satMaxTargetCount)>1?2:1,false);
 if(Has(role,26301+family)&&!role->GetFirstAura(26307)&&target->GetObjType()==otNpc&&static_cast<CNpc*>(target)->GetPetType()==0&&static_cast<CNpc*>(target)->GetNpcData()->bProfit&&static_cast<CNpc*>(target)->GetNpcData()->nQuality==nqElite){value+=30;Remove(role,26301+family);Append(role,26307,5000);}
 if(Has(role,26420+ClassIndex(role->GetClass()))&&target->GetHp()>0&&INT64(target->GetHp())*10<=INT64(target->GetAttr(catMaxHp))*4&&!role->GetFirstAura(26426)){value+=30;if(family==0)Append(role,26426);}
 const int charge=ChargeRoot(role->GetClass());if(Has(role,charge)){
  if(role->GetFirstAura(charge+2)){value+=50;if(role->GetClass()!=clsTaoist)Remove(role,charge+2);}
  else {auto* current=role->GetFirstAura(charge+1);int stacks=current?current->GetStackCount()+1:1;Remove(role,charge+1);if(stacks>=(ClassIndex(role->GetClass())==0||ClassIndex(role->GetClass())==2||ClassIndex(role->GetClass())==5?11:8))Append(role,charge+2,10000);else Append(role,charge+1,0,stacks);}
 }
 if(boss&&Has(role,27211))value=cqyh::talent::zhenmo::BossDamage(value,true);
 bullet->SetEffectValue(INT32((std::min)(value,INT64(INT_MAX))));
 if(value!=before&&std::strncmp(role->GetUserName(),"wsflow_",7)==0)INF("WS talent outgoing role=%u spell=%d target=%u before=%lld after=%lld holy_max=%d",role->GetObjID(),bullet->GetSpellID(),target->GetObjID(),before,value,holy);
}
void CWsTalent::Incoming(CRole* role,CBullet* bullet){
 if(!role||!bullet||bullet->GetBulletType()!=betDamage||bullet->GetEffectValue()<=0)return;
 const auto extra=Extended(role);int attack=bullet->GetSpellAttr(satAttackType);int resistance=attack==spatPhy||attack==spatStab||attack==spatArchery?extra.Get(cqyh::talent::ExtendedAttribute::PhysicalResistance):attack==spatMag||attack==spatTao?extra.Get(cqyh::talent::ExtendedAttribute::MagicalResistance):0;
 if(resistance>0){int before=bullet->GetEffectValue();int after=cqyh::talent::ResistanceAdjusted(before,resistance);bullet->SetEffectValue(after);if(std::strncmp(role->GetUserName(),"wsflow_",7)==0)INF("WS talent resistance role=%u spell=%d type=%d before=%d after=%d rate=%d",role->GetObjID(),bullet->GetSpellID(),attack,before,after,resistance);}
 // Secondary native copies still use real resistance, but never retrigger seals.
 if(cqyh::excellent::IsCopy(bullet))return;
 // Apply500 resistance to subsequent hits: this triggering hit uses the pre-trigger snapshot above.
 auto* attacker=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
 auto* attackerNpc=attacker&&attacker->GetObjType()==otNpc?static_cast<CNpc*>(attacker):nullptr;
 const bool eligible=attacker&&attacker!=role&&(attacker->GetObjType()==otRole||
  (attackerNpc&&cqyh::talent::zhenmo::Boss(true,attackerNpc->GetPetType()!=0,attackerNpc->GetNpcData()->nQuality)));
 if(cqyh::talent::zhenmo::TriggerStar(Has(role,27212),eligible,!role->IsDead(),bullet->GetEffectValue(),role->GetFirstAura(27213)!=nullptr,role->GetFirstAura(27214)!=nullptr)){
  if(CSpellConfig::GetInstance().FindAuraTemplate(27213)&&CSpellConfig::GetInstance().FindAuraTemplate(27214)&&
     Append(role,27213,cqyh::talent::zhenmo::StarDurationMs)){
   if(!Append(role,27214,cqyh::talent::zhenmo::StarCooldownMs))Remove(role,27213);
  }
 }
 int family=Family(role->GetClass());if(family<0||!Has(role,26410)||bullet->GetEffectValue()<=0)return;
 if(std::strncmp(role->GetUserName(),"wsflow_",7)==0)INF("WS talent guardian input role=%u hp=%d max=%d cooldown=%d damage=%d",role->GetObjID(),role->GetHp(),role->GetAttr(catMaxHp),role->GetFirstAura(26417)!=nullptr,int(bullet->GetEffectValue()));
 bool active=role->GetFirstAura(26411+family)!=nullptr;
 if(!active&&!role->GetFirstAura(26417)&&INT64(role->GetHp())*2<=role->GetAttr(catMaxHp)){
  Append(role,26417,180000);Append(role,26411+family,10000);active=true;
 }
 if(active){const int before=bullet->GetEffectValue();bullet->SetEffectValue(INT32(INT64(before)*85/100));if(std::strncmp(role->GetUserName(),"wsflow_",7)==0)INF("WS talent guard role=%u before=%d after=%d",role->GetObjID(),before,int(bullet->GetEffectValue()));}
}
void CWsTalent::Applied(CRole* role,CBullet* bullet,int actualDamage,bool killed){
 if(!role||!bullet||cqyh::excellent::IsCopy(bullet)||actualDamage<=0||role->IsDead())return;auto ext=Extended(role);int attack=bullet->GetSpellAttr(satAttackType);bool physical=attack==spatPhy||attack==spatStab||attack==spatArchery;bool magical=attack==spatMag||attack==spatTao;
 auto now=CGameWorld::GetInstance().GetGameTick();auto& next=physical?nextPhysicalRecovery_:nextMagicalRecovery_;
 int recovery=ext.Get(physical?cqyh::talent::ExtendedAttribute::PhysicalRecovery:cqyh::talent::ExtendedAttribute::MagicalRecovery);
 int amount=cqyh::talent::RecoveryAmount(role->GetAttr(cqyh::talent::MainAttackAttribute(role->GetClass())),recovery);
 if((physical||magical)&&amount>0&&now>next){int before=role->GetHp();role->DirectlyHpChange(amount);next=now+1000;if(std::strncmp(role->GetUserName(),"wsflow_",7)==0)INF("WS talent recovery role=%u type=%d requested=%d actual=%d",role->GetObjID(),attack,amount,role->GetHp()-before);}
 int family=ClassIndex(role->GetClass());auto* target=bullet->GetTarget();
 if(killed&&family>=0&&Has(role,26308+Family(role->GetClass()))&&target&&target->GetObjType()==otNpc&&static_cast<CNpc*>(target)->GetPetType()==0&&static_cast<CNpc*>(target)->GetNpcData()->bProfit){
  int tier=0;for(int i=0;i<5;++i)if(role->GetFirstAura(26450+family*5+i)){tier=i+1;break;}
  for(int i=0;i<5;++i)Remove(role,26450+family*5+i);Append(role,26450+family*5+(std::min)(tier,4),10000);Refresh(role);
  if(std::strncmp(role->GetUserName(),"wsflow_",7)==0)INF("WS talent hunting role=%u tier=%d main=%d",role->GetObjID(),(std::min)(tier+1,5),role->GetAttr(cqyh::talent::MainAttackAttribute(role->GetClass())));
 }
}


