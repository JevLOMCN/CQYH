#include "stdafx.h"
#include "ws_wushuang_runtime.h"
#include "equipment_extra.h"
#include "excellent_effects.h"
#include "role.h"
#include "item.h"
#include "item_bag.h"
#include "ws_peng_rules.h"
#include "ws_legend.h"
#include "spell_bullet.h"
#include "spell_config.h"
#include "aura_instance.h"
#include "game_world.h"
#include "message_handler.h"
#include "attr_modifier.h"
#include "ws_talent_effect_policy.h"
#include <map>
#include <array>
#include <tuple>
#include <fstream>
#include <sstream>
#include <algorithm>

namespace cqyh::equipment_extra { namespace {
#include "equipment_extra_catalog.generated.h"
const CatalogEntry* Entry(int id){auto i=std::lower_bound(std::begin(Catalog),std::end(Catalog),id,[](const auto& a,int b){return a.id<b;});return i!=std::end(Catalog)&&i->id==id?i:nullptr;}
int Clamp(INT64 n){return int(std::clamp<INT64>(n,0,INT_MAX));}
const std::map<std::string,int>& Policies(){static const auto p=[](){std::map<std::string,int> v{
 {"ProcMode",0},{"ProcBasisPointsPerPoint",10},{"ProcCapBasisPoints",2500},
 {"SlowReferenceDenominator",3000},{"FreezeReferenceDenominator",4000},{"DotReferenceDenominator",2000},
 {"DotMainMaximumBasisPoints",1000},{"DotTicks",3},{"DotIntervalMs",1000},
 {"FreezeDurationMs",2000},{"SlowDurationMs",2000},{"SlowPercent",50},{"ArmorPenetrationBasisPointsPerPoint",8}};
 std::ifstream f("commonconfig/setting/equipment_extra_balance.txt");std::string line,key,extra;int n;
 while(std::getline(f,line)){if(line.empty()||line[0]=='#')continue;std::istringstream s(line);if(!(s>>key>>n)||s>>extra||!v.count(key)||n<0||n>60000)continue;
  if(key=="ProcMode"&&n>1)continue;if(key=="SlowPercent"&&(n<1||n>90))continue;
  if(key=="DotTicks"&&(n<1||n>30))continue;
  if((key=="DotIntervalMs"||key=="FreezeDurationMs"||key=="SlowDurationMs"||key.find("Denominator")!=std::string::npos)&&n<100)continue;
  if((key=="ProcCapBasisPoints"||key=="DotMainMaximumBasisPoints")&&n>10000)continue;
  v[key]=n;}return v;}();return p;}
int P(const char* k){return Policies().at(k);}
using Source=std::tuple<UINT64,int,int>; // item GUID, equipped slot, exact AttributeID
struct State{CRole* owner{};UINT32 session{};std::map<Source,int> equipped;std::array<int,9> displayed{};bool displayReady{};};
auto& states=*new std::map<UINT32,State>;
bool Session(State& s,CRole* r){if(s.owner!=r)return false;if(!s.session)s.session=r->GetSessionID();return !s.session||s.session==r->GetSessionID();}
State* Existing(CRole* r){if(!r)return nullptr;auto i=states.find(r->GetObjID());return i!=states.end()&&Session(i->second,r)?&i->second:nullptr;}
State& Get(CRole* r){auto& s=states[r->GetObjID()];if(!Session(s,r))s=State{};s.owner=r;if(r->GetSessionID())s.session=r->GetSessionID();return s;}
struct Snapshot{std::array<int,128> value{};std::array<UINT64,128> fingerprint{};};
int WornCount(CRole* r,const Source& k){if(!r||!r->GetItemBag())return 0;auto* item=r->GetItemBag()->GetItem(CONSLOT_EQUIPPED,UINT8(std::get<1>(k)));
 if(!item||!item->m_bAttrEffective||item->m_iteminfo.m_llGuid!=std::get<0>(k))return 0;int count=0;
 for(unsigned i=0;i<5;++i)if(item->m_iteminfo.GetRandomAttribute(i)==std::get<2>(k))++count;return count;}
Snapshot Read(CRole* r){Snapshot out;
 cqyh::legend::Each(r,[&](const auto& step){
  if(step.a<0&&step.a>=-82)out.value[-step.a]+=step.v;
  if(step.b<0&&step.b>=-82)out.value[-step.b]+=step.w;
 });
 if(r&&r->GetItemBag())for(int i=0;i<NES_EQUIPMENT_TOTAL;++i){
  auto* it=r->GetItemBag()->GetItem(CONSLOT_EQUIPPED,UINT8(i));
  if(!it||!it->m_bAttrEffective||!it->m_iteminfo.m_byLevelupTimes)continue;
  auto* step=Peng::Find(it->m_iteminfo.m_nTemplateID,int(it->m_iteminfo.m_byLevelupTimes)-1);
  if(step&&step->wire)out.value[step->wire]+=step->value;
 }
 auto* s=Existing(r);if(!s)return out;
 for(const auto& pair:s->equipped){const auto& key=pair.first;auto* e=Entry(std::get<2>(key));if(!e)continue;int n=(std::min)(pair.second,WornCount(r,key));if(n<=0)continue;
  out.value[e->wire]=Clamp(INT64(out.value[e->wire])+INT64(n)*e->points);
  out.fingerprint[e->wire]^=(std::get<0>(key)*1099511628211ULL)^(UINT64(e->id)<<17)^UINT64(n*131+std::get<1>(key));
 }return out;}
INT32 Modify(void* target,BOOL rollback,INT32 wire,INT32 points,INT32 id,void*){
 auto* c=static_cast<CCharacter*>(target);if(!c||c->GetObjType()!=otRole)return mrcError;
 // RollBackExtraNode negates all three parameters. Normalize identity only here.
 wire=abs(wire);points=abs(points);id=abs(id);auto* e=Entry(id);if(!e||e->wire!=wire||e->points!=points)return mrcError;
 auto* r=static_cast<CRole*>(c);auto* item=r->GetPendingItem();int slot=r->GetPendingItemSlot();
 if(!item||slot<0||slot>=NES_EQUIPMENT_TOTAL)return mrcError;auto& s=Get(r);Source key{item->m_iteminfo.m_llGuid,slot,id};
 auto i=s.equipped.find(key);if(rollback){if(i!=s.equipped.end()&&--i->second<=0)s.equipped.erase(i);}else ++s.equipped[key];
 return mrcTrue;
}
struct Bind{CCharacter* ptr{};UINT32 id{},session{};};
Bind Bound(CCharacter* c){return {c,c?c->GetObjID():0,c&&c->GetObjType()==otRole?static_cast<CRole*>(c)->GetSessionID():0};}
bool Live(const Bind& b){auto* c=CGameWorld::GetInstance().FindValidCharacter(b.id);return c&&c==b.ptr&&!c->IsDeleteSelf()&&(!b.session||(c->GetObjType()==otRole&&static_cast<CRole*>(c)->GetSessionID()==b.session));}
bool Enemy(CRole* r,CCharacter* c){return r&&c&&r!=c&&!r->IsDead()&&!c->IsDead()&&r->GetScene()&&r->GetScene()==c->GetScene()&&r->CanAttack(c);}
struct Effect{Bind owner,target;CScene* scene{};UINT32 instance{};int aura{},wire{},spell{},attack{},raw{},remaining{},slowDelta{};UINT64 fingerprint{};};
using EffectKey=std::pair<UINT32,UINT32>; // target ID, native aura instance ID
auto& effects=*new std::map<EffectKey,Effect>;
bool Owned(const Effect& e,CRole* r){return e.owner.ptr==r&&e.owner.id==r->GetObjID()&&e.owner.session==r->GetSessionID();}
void UndoSlow(const Effect& e){if(e.slowDelta&&Live(e.target)){auto* t=e.target.ptr;t->GetAttrList().AddAttrB(t,catWalkSpeed,-e.slowDelta);t->GetAttrList().AddAttrB(t,catRunSpeed,-e.slowDelta);t->DecControlCount(cclSlowed);}}
void Cancel(EffectKey key){auto i=effects.find(key);if(i==effects.end())return;auto e=i->second;effects.erase(i);UndoSlow(e);
 if(Live(e.target)){auto* a=e.target.ptr->GetAura(e.instance);if(a&&a->GetID()==e.aura&&a->GetCasterID()==e.owner.id)e.target.ptr->RemoveAura(a,FALSE);}}
bool Chance(int strength,int resistance,int denominator){const INT64 net=(std::max)(INT64(0),INT64(strength)-resistance);if(!net)return false;
 INT64 bp=P("ProcMode")==1?net*RATE_MAX/(net+denominator):net*P("ProcBasisPointsPerPoint");
 return g_Random(RATE_MAX)<(std::min)(bp,INT64(P("ProcCapBasisPoints")));}
int Resistance(CCharacter* t,int wire){return t&&t->GetObjType()==otRole?Value(static_cast<CRole*>(t),wire):0;}
void Proc(CRole* r,CCharacter* target,CBullet* bullet,const Snapshot& s,int wire,int resist,int aura,int attack){
 int denom=P(wire==77?"SlowReferenceDenominator":wire==78?"FreezeReferenceDenominator":"DotReferenceDenominator");
 if(!Chance(s.value[wire],Resistance(target,resist),denom))return;auto* tpl=CSpellConfig::GetInstance().FindAuraTemplate(aura);if(!tpl)return;
 const bool dot=wire==79||wire==80;int duration=dot?P("DotTicks")*P("DotIntervalMs"):P(wire==77?"SlowDurationMs":"FreezeDurationMs");
 // Clone only the per-instance metadata: native template/control immunity and
 // stacking policy are unchanged. No transient equipment proc is persisted.
 CAura local;tpl->CopyTo(&local);local.SetAttr(aatSaveToDB,0);local.SetAttr(aatDuration,duration);
 if(dot){local.SetAttr(aatDelay,P("DotIntervalMs"));local.SetAttr(aatInterval,P("DotIntervalMs"));}
 if(wire==77)local.SetAttr(aatOnAppend,0); // adjustable native speed+control below
 auto* a=target->AppendAura(&local,r,r->GetObjID(),nullptr,CONVERT_TIME(duration),1,bullet->GetSpellID(),bullet->GetSpellLevel());
 if(!a||a->GetCasterID()!=r->GetObjID()||a->GetID()!=aura)return;
 EffectKey key{target->GetObjID(),a->GetInstanceID()};auto old=effects.find(key);if(old!=effects.end()){UndoSlow(old->second);effects.erase(old);}
 Effect e{Bound(r),Bound(target),r->GetScene(),a->GetInstanceID(),aura,wire,bullet->GetSpellID(),attack,
 Clamp((std::max)(INT64(0),INT64(r->GetAttr(cqyh::talent::MainAttackAttribute(r->GetClass()))))*P("DotMainMaximumBasisPoints")/RATE_MAX),dot?P("DotTicks"):0,0,s.fingerprint[wire]};
 if(wire==77){e.slowDelta=RATE_MAX*P("SlowPercent")/(100-P("SlowPercent"));
  target->GetAttrList().AddAttrB(target,catWalkSpeed,e.slowDelta);target->GetAttrList().AddAttrB(target,catRunSpeed,e.slowDelta);target->IncControlCount(cclSlowed);cqyh::wushuang::ControlApplied(target,cclSlowed,a);target->BreakCast(TRUE,TRUE);}
 effects[key]=e;
}
} // namespace
ModifierFunc* Modifier386(){static ModifierFunc f{Modify,TRUE};return &f;}
bool ReadyAttribute(int id){return Entry(id)!=nullptr;}
int Value(CRole* r,int wire){return wire>=0&&wire<128?Read(r).value[wire]:0;}
int DisplayValue(CRole* r,int wire){
 const int points=Value(r,wire);
 if(wire==69||wire==70)return int((std::min)(INT64(RATE_MAX),INT64(points)*P("ArmorPenetrationBasisPointsPerPoint")));
 if(wire>=77&&wire<=82){
  const bool resistance=wire==81||wire==82;
  const int denominator=P(wire==77||wire==81?"SlowReferenceDenominator":wire==78||wire==82?"FreezeReferenceDenominator":"DotReferenceDenominator");
  const INT64 bp=P("ProcMode")==1?INT64(points)*RATE_MAX/(INT64(points)+denominator):INT64(points)*P("ProcBasisPointsPerPoint");
  // Self nominal chance only. Never subtract self or selected-target resistance.
  // The approved25% cap is only for triggering, not resistance display.
  return int((std::min)(bp,INT64(resistance?RATE_MAX:P("ProcCapBasisPoints"))));
 }
 return points; //100 magic hit is already basis points;85..88 remain raw integers.
}
int MagicAccurate(CRole* r){return Value(r,100);}
int ArmorPenetration(CRole* r,int attack){bool physical=attack==spatPhy||attack==spatStab||attack==spatArchery;bool magical=attack==spatMag||attack==spatTao;
 return physical||magical?int((std::min)(INT64(RATE_MAX),INT64(Value(r,physical?69:70))*P("ArmorPenetrationBasisPointsPerPoint"))):0;}
void Applied(CRole* r,CBullet* b,int damage,bool killed){
 if(!r||!b||damage<=0||killed||excellent::IsCopy(b)||b->GetBulletType()!=betDamage||b->GetEffectFlag().CheckFlag(sfbMiss)||b->GetEffectFlag().CheckFlag(sfbDodge)||b->GetEffectFlag().CheckFlag(sfbImmune))return;auto* t=b->GetTarget();if(!Enemy(r,t))return;
 auto s=Read(r);const int attack=b->GetSpellAttr(satAttackType);const bool physical=attack==spatPhy||attack==spatStab||attack==spatArchery,magical=attack==spatMag||attack==spatTao;
 if(!physical&&!magical)return;
 if(s.value[77]>0)Proc(r,t,b,s,77,81,2576,attack);
 // Current StringMap says MELEE, never ranged archery or ranged magic.
 if(s.value[78]>0&&(attack==spatPhy||attack==spatStab)&&b->GetSpellAttr(satUseWeaponRange))Proc(r,t,b,s,78,82,2577,attack);
 if(physical&&s.value[79]>0)Proc(r,t,b,s,79,83,2578,spatPhy);
 if(magical&&s.value[80]>0)Proc(r,t,b,s,80,84,2579,spatMag);
}
void AuraTimeup(CAuraInstance* a,CCharacter* t){if(!a||!t)return;EffectKey key{t->GetObjID(),a->GetInstanceID()};auto i=effects.find(key);if(i==effects.end())return;
 const auto e=i->second;if(e.aura!=a->GetID()||(e.wire!=79&&e.wire!=80)||e.remaining<=0||a->NeedRemove())return;
 if(!Live(e.owner)||!Live(e.target)){Cancel(key);return;}auto* r=static_cast<CRole*>(e.owner.ptr);
 if(!Enemy(r,t)||e.scene!=t->GetScene()||Read(r).fingerprint[e.wire]!=e.fingerprint){Cancel(key);return;}
 --i->second.remaining;if(e.raw>0)excellent::FixedDamage(r,t,e.spell,e.raw,e.attack);
}
void AuraRemoved(CAuraInstance* a,CCharacter* t){if(!a||!t)return;auto i=effects.find({t->GetObjID(),a->GetInstanceID()});if(i==effects.end()||i->second.aura!=a->GetID())return;
 auto e=i->second;effects.erase(i);UndoSlow(e);}
void Tick(CRole* r){if(!r)return;auto s=Read(r);std::vector<EffectKey> cancel;
 for(const auto& pair:effects){const auto& e=pair.second;if(!Owned(e,r))continue;
  auto* a=Live(e.target)?e.target.ptr->GetAura(e.instance):nullptr;
  if(r->IsDead()||!a||a->NeedRemove()||e.target.ptr->IsDead()||e.scene!=r->GetScene()||e.scene!=e.target.ptr->GetScene()||s.fingerprint[e.wire]!=e.fingerprint)cancel.push_back(pair.first);
 }for(auto k:cancel)Cancel(k);
 auto* state=Existing(r);if(!state)return;for(auto i=state->equipped.begin();i!=state->equipped.end();)if(!WornCount(r,i->first))i=state->equipped.erase(i);else ++i;
 if(r->IsLoading()||!r->GetScene()||!r->GetSessionID()){state->displayReady=false;return;}
 const int ids[9]{100,69,70,77,78,79,80,81,82};std::array<int,9> now{};for(int i=0;i<9;++i)now[i]=s.value[ids[i]];
 if(!state->displayReady||now!=state->displayed)if(CCliMessageHandler::GetInstance().DoTalentAttributes(r)){state->displayed=now;state->displayReady=true;}
}
void Forget(CRole* r){if(!r)return;std::vector<EffectKey> keys;for(const auto& p:effects)if(p.second.owner.ptr==r||p.second.target.ptr==r)keys.push_back(p.first);for(auto k:keys)Cancel(k);
 auto i=states.find(r->GetObjID());if(i!=states.end()&&i->second.owner==r)states.erase(i);}
}
