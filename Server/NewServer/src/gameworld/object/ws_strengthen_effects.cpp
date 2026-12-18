#include "stdafx.h"
#include "ws_strengthen_effects.h"
#include "role.h"
#include "game_world.h"
#include "spell_bullet.h"
#include "spell_set.h"
#include "spell.h"
#include "spell_config.h"
#include "aura_instance.h"
#include <map>
#include <algorithm>
namespace cqyh::strengthen {
namespace {
struct Status {int speedUntil{},speedRate{},speedReady{},soulReady{},shieldUntil{},absorb{};};
struct Mark {CCharacter* target;unsigned owner;int until,amount;};
std::map<unsigned,Status> state;
std::map<unsigned,Mark> broken;
int Frame(){return CGameWorld::GetInstance().GetGameFrame();}
CSpell* Active(CRole* r,int id){
 if(!r||r->IsDead())return nullptr;
 auto* set=r->GetSpellBook().GetSpellSet(id);
 return set&&set->GetActualLevel()>=1?set->GetSpell():nullptr;
}
// These native status records are indicators only. The existing combat
// calculations remain authoritative, so the same bonus is never applied twice.
void Indicate(CCharacter* target, CRole* owner, CSpell* skill, int id, int duration) {
 if (auto* data=CSpellConfig::GetInstance().FindAuraTemplate(id))
  target->AppendAura(data,owner,owner->GetObjID(),skill->GetExParam(),duration,1,skill->GetID(),skill->GetLevel());
}
void EndIndicator(CCharacter* target,int id,unsigned owner) {
 if(auto* aura=target->GetFirstAura(id);aura&&!aura->NeedRemove()&&aura->GetCasterID()==owner)
  target->RemoveAura(aura,TRUE);
}
bool Marked(CCharacter* t,unsigned owner){
 for(int type=auetNone;type<auetTotal;++type){
  auto* a=t->GetAuraList().BeginAura(type);
  while((a=t->GetAuraList().NextAura(type,a))!=nullptr)
   if(a->GetCasterID()==owner&&a->GetID()>=20440&&a->GetID()<=20443&&!a->NeedRemove())return true;
 }
 return false;
}
}
void Reset(CRole* r,int id){
 if(!r)return;
 unsigned owner=r->GetObjID();
 if(id==2144)EndIndicator(r,21440,owner);
 if(id==3304)EndIndicator(r,33040,owner);
 if(id==3303)EndIndicator(r,33030,owner);
 auto pos=state.find(owner);
 if(pos!=state.end()){
  if(!id)state.erase(pos);
  else if(id==2144)pos->second.speedUntil=0;
  else if(id==3304)pos->second.absorb=0;
 }
 if(!id||id==2143)for(auto i=broken.begin();i!=broken.end();)
  if(i->second.owner==owner||(!id&&i->first==owner)){
   if(id==2143 && i->second.until>Frame()){
    auto* t=CGameWorld::GetInstance().FindValidCharacter(i->first);
    if(t && t==i->second.target)EndIndicator(t,21430,owner);
   }
   i=broken.erase(i);
  }else ++i;
}
void Applied(CCharacter* caster,CCharacter* victim,CBullet* hit){
 if(!caster||caster->GetObjType()!=otRole||!victim||victim->IsDead()||!hit)return;
 auto* r=static_cast<CRole*>(caster);if(r->GetClass()!=clsArcher)return;
 const int spell=hit->GetSpellID(),now=Frame();
 if(spell==2043||(spell>=20430&&spell<=20433)){
  if(auto* s=Active(r,2143);s&&g_Random(RATE_MAX)<s->GetExParam()->m_nX[1]){
   for(auto i=broken.begin();i!=broken.end();)if(i->second.until<=now)i=broken.erase(i);else ++i;
   Indicate(victim,r,s,21430,CONVERT_TIME(6000));
   broken[victim->GetObjID()]={victim,r->GetObjID(),now+CONVERT_TIME(6000),s->GetExParam()->m_nX[0]};
  }
 }
 auto* s=Active(r,2144);if(!s)return;
 auto& x=state[r->GetObjID()];if(now<x.speedReady||!Marked(victim,r->GetObjID()))return;
 if(g_Random(RATE_MAX)>=s->GetExParam()->m_nX[0])return;
 Indicate(r,r,s,21440,CONVERT_TIME(5000));
 x.speedRate=-s->GetExParam()->m_nX[2];x.speedUntil=now+CONVERT_TIME(5000);x.speedReady=now+CONVERT_TIME(9000);
}
int ArmorLoss(CCharacter* target){
 if(!target)return 0;auto i=broken.find(target->GetObjID());
 if(i==broken.end())return 0;
 if(i->second.target!=target||i->second.until<=Frame()){broken.erase(i);return 0;}
 return i->second.amount;
}
int ShotDelay(CCharacter* c,int frames){
 if(frames<=1||c->GetObjType()!=otRole||static_cast<CRole*>(c)->GetClass()!=clsArcher)return frames;
 auto i=state.find(c->GetObjID());if(i==state.end()||Frame()>=i->second.speedUntil)return frames;
 return (std::max)(1,frames*(10000-std::clamp(i->second.speedRate,0,3000))/10000);
}
void SoulHit(CRole* r,int damage){
 auto* s=Active(r,3303);if(!s||damage<=0||r->GetHp()>=r->GetAttr(catMaxHp))return;
 auto& x=state[r->GetObjID()];if(x.soulReady>Frame())return;
 // The client supplies no numeric heal for 3303. Local trial: 1/2/3% of damage once per second.
 Indicate(r,r,s,33030,CONVERT_TIME(1000));
 x.soulReady=Frame()+CONVERT_TIME(1000);
 r->ChangeHp((std::max)(1,int(INT64(damage)*s->GetLevel()/100)),cdrSpell);
}
void Crystal(CCharacter* c){
 if(c->GetObjType()!=otRole)return;
 auto* r=static_cast<CRole*>(c);auto* skill=Active(r,3304);if(!skill)return;
 auto& x=state[r->GetObjID()];
 x.shieldUntil=Frame()+CONVERT_TIME(skill->GetExParam()->m_nX[0]);x.absorb=skill->GetExParam()->m_nX[1];
 if(x.absorb>0)Indicate(r,r,skill,33040,CONVERT_TIME(skill->GetExParam()->m_nX[0]));
}
void Shield(CCharacter* target,CBullet* b){
 if(!target||target->GetObjType()!=otRole||!b||b->GetEffectValue()<=0)return;
 auto i=state.find(target->GetObjID());if(i==state.end())return;
 auto& s=i->second;if(s.shieldUntil<=Frame()||s.absorb<=0)return;
 const int n=int((std::min)(INT64(s.absorb),INT64(b->GetEffectValue())));
 s.absorb-=n;b->SetEffectValue(b->GetEffectValue()-n);
 if(!s.absorb)EndIndicator(target,33040,target->GetObjID());
}
}

