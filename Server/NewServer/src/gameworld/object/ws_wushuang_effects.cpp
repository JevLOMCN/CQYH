#include "stdafx.h"
#include "ws_wushuang_runtime.h"
#include "ws_wushuang_sword.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "scene.h"
#include "spell.h"
#include "spell_instance.h"
#include "spell_bullet.h"
#include "spell_config.h"
#include "spell_book.h"
#include "target_scanner.h"
#include "aura_instance.h"
#include "message_handler.h"
#include "game_world.h"
#include "tabfile.h"
#include "excellent_effects.h"
#include <map>
#include <set>
#include <tuple>
#include <vector>
#include <algorithm>
#include <cstring>

namespace cqyh::wushuang {
namespace {
int Now(){return int(CGameWorld::GetInstance().GetGameFrame());}
int Ms(int n){return CONVERT_TIME(n);}
int Clamp(INT64 n){return int(std::clamp<INT64>(n,0,2147483647));}
bool Roll(int n){return n>0&&g_Random(10000)<std::clamp(n,0,10000);}
bool Player(CCharacter* c){return c&&c->GetObjType()==otRole;}
CRole* Owner(CCharacter* c){return !c?nullptr:Player(c)?static_cast<CRole*>(c):c->GetHostID()?CGameWorld::GetInstance().FindRole(c->GetHostID()):nullptr;}
bool Wild(CCharacter* c){return c&&c->GetObjType()==otNpc&&!c->GetHostID()&&!static_cast<CNpc*>(c)->GetPetType();}
bool Enemy(CRole* r,CCharacter* c){return r&&c&&r!=c&&!r->IsLoading()&&!r->IsDead()&&!c->IsDead()&&!c->IsDeleteSelf()&&r->GetScene()&&r->GetScene()==c->GetScene()&&r->CanAttack(c);}
struct Rule{const char* name;int value,minimum,maximum;};
const std::map<std::string,int>& Balance(){static const auto v=[](){
 const Rule defaults[]={
  {"MeteorWaveIntervalMs",1000,100,10000},
  {"ShieldDodgeBasisPoints",9000,0,10000},{"ShieldDispelIntervalMs",1000,100,10000},{"DragonSoulHighHitBasisPoints",2000,1,10000},{"DragonSoulHealBasisPoints",100,0,10000},{"DragonSoulHolyBasisPoints",10,0,10000},
  {"AreaExtraDamageBasisPoints",2500,0,10000},{"StrideSpeedBasisPoints",1000,0,5000},{"MarkDurationMs",10000,1000,60000},{"SupremePeriodMs",30000,1000,3600000},{"SupremeHolyDurationMs",10000,1000,60000},{"GoldenArmorDurationMs",5000,1000,60000},{"SweetRainCooldownMs",30000,1000,3600000},
  {"MeteorDamageScaleBasisPoints",10000,1,100000}};
 std::map<std::string,int> out;for(auto d:defaults)out[d.name]=d.value;
 char path[1024];snprintf(path,sizeof(path),"%s/setting/wushuang_effects.txt",CGameWorld::GetInstance().GetConfigPath());CTabFile tab;
 if(tab.Init(path,0))for(unsigned i=0;i<tab.GetRowCount();++i){char key[80]{};int value=0;if(!tab.ReadData("Key",i,key,sizeof(key))||!tab.ReadData("Value",i,value))continue;
  for(auto d:defaults)if(!std::strcmp(key,d.name)){if(value>=d.minimum&&value<=d.maximum)out[key]=value;else WRN("WS Wushuang invalid balance key=%s",key);}}
 return out;
 }();return v;}
int B(const char* key){return Balance().at(key);}
struct Bind{CCharacter* ptr{};unsigned id{},session{};};
Bind Bound(CCharacter* c){return {c,c?c->GetObjID():0,Player(c)?static_cast<CRole*>(c)->GetSessionID():0};}
bool Live(const Bind& b){auto* c=CGameWorld::GetInstance().FindValidCharacter(b.id);return c&&c==b.ptr&&(!b.session||(Player(c)&&static_cast<CRole*>(c)->GetSessionID()==b.session));}
struct Change{int attr,value;bool percent=false;};
struct Buff{unsigned auraInstance{};int auraId{};Bind source,target;CScene* scene{};int parent{},semantic{},until{},reduction{},flat{},shield{},holyLow{},holyHigh{},holyDefLow{},holyDefHigh{},resistance{},dodge{},leechResist{},slow{};std::vector<Change> changes;};
using Key=std::tuple<unsigned,int,unsigned>;
auto& buffs=*new std::map<Key,Buff>;
struct Local{CRole* owner{};unsigned session{};CScene* scene{};int active{},level{},lastSpell=-1,lastSerial=-1,lastCast=-1,lastStart=-1,meteorRemaining{},meteorNext{},meteorLevel{},nextSecond{},supremeNext{},waterNext{},dispelNext{};std::map<int,int> gates;std::vector<Change> passive;};
auto& locals=*new std::map<unsigned,Local>;
Local& Get(CRole* r){auto& x=locals[r->GetObjID()];if(x.owner!=r||x.session!=r->GetSessionID()){x=Local{};x.owner=r;x.session=r->GetSessionID();}return x;}
int GateKey(CRole* r,int id){const auto* m=data::FindMingwu(id,r->GetClass());return MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,m?m->spell:id);}
bool Gate(CRole* r,int id,int duration){if(!r||duration<=0||!r->GetCoolDown().CheckReady(GateKey(r,id)))return false;INT32 frames=Ms(duration);return r->AddCooldown(GateKey(r,id),frames)!=FALSE;}
bool ReadyGate(CRole* r,int id){return r&&r->GetCoolDown().CheckReady(GateKey(r,id));}
int Level(CRole* r,int spell){const auto* skill=data::FindSpell(spell);return r&&skill?Progress(r).skills[skill->id-1].level:0;}
const data::Params* Params(CRole* r,int spell){return Parameters(spell,Level(r,spell));}
int X(const data::Params* p,int n){return p?p->x[n-1]:0;}
int MainMin(int cls){static const int v[]={catPhyAtk,catMagAtk,catStabAtk,catArcheryAtk,catTaoAtk,catPhyAtk,catMagAtk};return cls>=0&&cls<7?v[cls]:catPhyAtk;}
int MainMax(int cls){return MainMin(cls)+1;}
int AttackType(int cls){static const int v[]={spatPhy,spatMag,spatStab,spatArchery,spatTao,spatPhy,spatMag};return cls>=0&&cls<7?v[cls]:spatPhy;}
void Apply(CCharacter* c,const Change& x,int sign){if(x.percent)c->GetAttrList().AddAttrB(c,x.attr,sign*x.value);else c->GetAttrList().AddAttrA(c,x.attr,sign*x.value);}
// Native visibility only. No modifiers in these templates: changes are owned by Buff.
int StatusId(int semantic,int level){
 const int tier=(level>=10)+(level>=20)+(level>=30);
 switch(semantic){
 case 4800:return 48000+2*tier;
 case 4801:return 48010+2*tier;
 case 48010:return 48011+2*tier;
 case 4803:return 48030+tier;
 case 4802:return 48020;
 case 4835:return 48350;
 case 4806:return 48061;
 case 4807:return 48070;
 case 4808:return 48080;
 case 48080:return 48081;
 case 4809:return 48090;
 case 4810:return 48100;
 case 4811:return 48110;
 case 4812:return 48120;
 case 4813:return 48130;
 case 4814:return 48140;
 case 48140:return 48141;
 case 4815:return 48150;
 case 4836:return 48361;
 case 48360:return 48362;
 case 4837:return 48370;
 case 4844:return 48441;
 default:return 0;
 }
}
void Undo(const Buff& b){
 if(!Live(b.target))return;
 auto* c=b.target.ptr;
 for(auto x:b.changes)Apply(c,x,-1);
 if(b.slow)c->DecControlCount(cclSlowed);
 if(b.auraInstance){
  auto* a=c->GetAura(b.auraInstance);
  if(a&&!a->NeedRemove()&&a->GetID()==b.auraId&&a->GetCasterID()==b.source.id)c->RemoveAura(a,TRUE);
 }
}
bool Valid(const Buff& b){return Live(b.source)&&Live(b.target)&&!b.source.ptr->IsDead()&&!b.target.ptr->IsDead()&&b.source.ptr->GetScene()==b.scene&&b.target.ptr->GetScene()==b.scene&&Unlocked(static_cast<CRole*>(b.source.ptr))&&Progress(static_cast<CRole*>(b.source.ptr)).active==b.parent&&Now()<b.until;}
Buff* Own(CRole* r,int id){if(!r)return nullptr;auto it=buffs.find({r->GetObjID(),id,r->GetObjID()});return it!=buffs.end()&&Valid(it->second)?&it->second:nullptr;}
Buff& Set(CRole* r,CCharacter* target,int semantic,int parent,int duration,std::vector<Change> changes={}){
 const Key key{r->GetObjID(),semantic,target->GetObjID()};auto old=buffs.find(key);if(old!=buffs.end()){Undo(old->second);buffs.erase(old);}
 Buff value;value.source=Bound(r);value.target=Bound(target);value.scene=r->GetScene();value.parent=parent;value.semantic=semantic;value.until=Now()+Ms(duration);value.changes=std::move(changes);
 const int level=Progress(r).skills[parent-1].level;
 value.auraId=StatusId(semantic,level);
 if(value.auraId&&duration>0){
  auto* tpl=CSpellConfig::GetInstance().FindAuraTemplate(value.auraId);
  const int root=semantic==48010?4801:semantic==48080?4808:semantic==48140?4814:semantic==48360?4836:semantic;
  if(tpl){
   if(auto* a=target->AppendAura(tpl,r,r->GetObjID(),nullptr,Ms(duration),1,root,1))
    value.auraInstance=a->GetInstanceID();
  }else WRN("WS missing display aura=%d",value.auraId);
 }
 for(auto c:value.changes)Apply(target,c,1);
 return buffs.emplace(key,std::move(value)).first->second;
}
void Speed(CRole* r,int id,int parent,int duration,int amount){Set(r,r,id,parent,duration,{{catWalkSpeed,-amount,true},{catRunSpeed,-amount,true}});}
int RandomRange(int a,int b){a=(std::max)(0,a);b=(std::max)(a,b);return a+g_Random((std::min)(INT64(2147483647),INT64(b)-a+1));}
// Child identities follow existing native weapon-rune families. Taoist pet
// identities come from exact current MDF175/176+PET type mappings, not ID guesses.
int Family(int id){while(id>=10000)id/=10;switch(id){
 case 1430:return 1032;case 1431:return 1033;case 1432:return 1034;case 1433:return 1036;case 1434:return 1038;case 1435:return 1042;case 1436:return 1043;case 1437:return 1049;case 1450:return 1050;case 1451:return 1051;
 case 1930:return 1531;case 1931:return 1535;case 1932:return 1539;case 1934:return 1541;case 1732:return 1532;case 2143:return 2043;
 case 1600:case 1601:return 1203;case 1602:return 1208;case 1603:case 1604:return 1210;case 1219:case 1304:return 1204;case 3217:return 3201;case 3218:return 3207;case 3028:return 3005;case 2059:return 2041;default:return id;}}
int Source(CBullet* b){auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* owner=Owner(c);
 if(c&&c->GetObjType()==otNpc&&owner&&owner->GetClass()==clsTaoist&&owner->GetPetIndex(c->GetObjID())>=0){
  switch(static_cast<CNpc*>(c)->GetPetType()){case 2:case 4:case 7:case 8:return 3003;case 1:case 5:case 6:case 9:return 3008;case 10:case 11:case 12:case 13:return 3024;default:break;}}
 return Family(b->GetSpellID());
}
int ExtraScale(CBullet* b,int value,bool pets=false){auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());return b->GetSpellAttr(satMaxTargetCount)>1||(pets&&c&&c->GetHostID())?Clamp(INT64(value)*B("AreaExtraDamageBasisPoints")/10000):value;}
struct Copy{Bind source,target;int spell{},raw{},type{};};
auto& copies=*new std::map<CBullet*,Copy>;
thread_local const Copy* creating=nullptr;
bool CopySpell(CCharacter* r,CSpell* s){return creating&&r==creating->source.ptr&&s&&s->GetID()==creating->spell;}
bool CopyBullet(CBullet* b){return copies.find(b)!=copies.end();}
// spell_var_green 48000, levels 1-30. X1 in basis points, X2 flat.
struct MeteorPower{int factor,bonus;};
constexpr MeteorPower meteorPower[]={
 {7500,35},{7600,36},{7700,37},{7800,38},{7900,39},
 {8000,40},{8100,41},{8200,42},{8300,43},{8900,47},
 {9000,48},{9100,49},{9200,50},{9300,51},{9400,52},
 {9500,53},{9600,54},{9700,55},{9800,56},{10400,60},
 {10500,61},{10600,62},{10700,63},{10800,64},{10900,65},
 {11000,66},{11100,67},{11200,68},{11300,69},{12000,75},
};
void Meteor(CRole* r,int level){
 if(level<1||level>30||!r->GetRegion())return;
 constexpr int source=48000;
 const int tier=(level>=10)+(level>=20)+(level>=30);
 const int visual=48001+tier;
 auto& catalog=CSpellConfig::GetInstance();
 auto* base=catalog.FindSpellTemplate(source,1,0);
 auto* shape=catalog.FindSpellTemplate(visual,1,0);
 if(!base||!shape)return;
 CTargetScanner scan;
 if(!scan.Init(r,shape,r->GetFaceDirection()))return;
 scan.SetCenterPt(r->GetX(),r->GetY(),r->GetZ());
 scan.SetTargetPt(r->GetX(),r->GetY(),r->GetZ());
 if(!scan.Scan(r->GetRegion(),r))return;
 std::vector<unsigned> targets;
 scan.BeginTarget();
 while(auto* n=scan.NextTarget()){
  auto* c=CGameWorld::GetInstance().FindValidCharacter(n->dwTargetID);
  if(!Wild(c)||!Enemy(r,c))continue;
  targets.push_back(c->GetObjID());
  if(targets.size()>=unsigned(shape->GetAttr(satMaxTargetCount)))break;
 }
 if(targets.empty())return;
 const auto power=meteorPower[level-1];
 const auto baseDamage=INT64(r->GetAttr(MainMax(r->GetClass())))*power.factor/10000+power.bonus;
 const int raw=Clamp(baseDamage*B("MeteorDamageScaleBasisPoints")/10000);
 if(!raw)return;
 const int attack=AttackType(r->GetClass());
 CSpellCopy copy;base->CopyTo(&copy);copy.SetAttr(satCastType,spctSubSpell);std::memset(copy.GetData()->m_ExCastPoint,0,sizeof(copy.GetData()->m_ExCastPoint));
 copy.SetAttr(satAttackType,attack);copy.SetAttr(satJudgeType,spjtDirectly);copy.SetAttr(satLockType,spltObject);copy.SetAttr(satTargetObjType,3);copy.SetAttr(satTargetRelationship,4);copy.SetAttr(satTargetCheckNode,0);
 for(int attr:{satBeforeRoll,satAfterRoll,satBeforeEffect,satAfterEffect,satOnCast,satOnPrepare,satInitialCostValue,satInitialCostValuePct,satDurativeCostValue,satDurativeCostValuePct,satSelfCoolDown})copy.SetAttr(attr,0);
 copy.SetAttr(satCoolDownTriggerType,spcdtOnPrepare);copy.GetData()->m_nCdGrpCount=0;copy.SetAttr(satMaxGrids,1000);copy.SetAttr(satIgnoreObstacle,1);copy.SetAttr(satAffectedByNpcParam,0);copy.SetAttr(satSpeed,0);
 Copy value{Bound(r),{},source,raw,betDamage};
 struct Scope{
  const Copy* old;
  explicit Scope(const Copy& x):old(creating){creating=&x;}
  ~Scope(){creating=old;}
 }scope(value);
 CSpellInstance instance;
 if(instance.Init(&copy,r,r->GetObjID(),Now(),r->GetX(),r->GetY(),r->GetZ())!=errSuccess)return;
 auto& scanner=instance.GetScanner();
 if(!scanner.Init(r,&copy,r->GetFaceDirection()))return;
 scanner.SetCenterPt(r->GetX(),r->GetY(),r->GetZ());
 const auto before=r->GetLastTargetID();
 int sent=0;
 for(auto id:targets){
  auto* target=CGameWorld::GetInstance().FindValidCharacter(id);
  if(!Wild(target)||!Enemy(r,target))continue;
  value.target=Bound(target);
  scanner.SetTargetPt(target->GetX(),target->GetY(),target->GetZ());
  if(r->CheckTarget(&instance,target)!=errSuccess)continue;
  scanner.LockTarget(target);
  if(scanner.DoSingleBullet(&instance,r,target,r,betDamage,TRUE))++sent;
 }
 r->SetLastTargetID(before);
 if(!sent)return;
 // The bullet already holds its own 48000 data. Show the tier FX with the
 // actual target list once per wave, without replaying the parent's action.
 auto& msg=CCliMessageHandler::GetInstance();
 instance.SetIDLevelRune(visual,1,0);
 msg.DoCharCastSpell(r,&instance,r);
 instance.SetIDLevelRune(source,1,0);
 msg.DoCharCastSpell(r,&instance,r);
}
struct Cost{Bind owner;CSpell* instance{};int spell{},serial{},started{},until{},reduction{};bool proc{};};
auto& costs=*new std::map<CSpell*,Cost>;
auto& slows=*new std::map<CAuraInstance*,std::pair<Bind,int>>;
void ClearSlow(CRole* r){
 std::vector<CAuraInstance*> remove;for(const auto& at:slows)if(at.second.first.ptr==r&&Live(at.second.first)&&at.first->GetID()==at.second.second&&!at.first->NeedRemove())remove.push_back(at.first);
 for(auto* a:remove)r->RemoveAura(a,TRUE);
 for(auto it=buffs.begin();it!=buffs.end();)if(it->second.target.ptr==r&&it->second.slow){Undo(it->second);it=buffs.erase(it);}else ++it;
}
}

bool CanCast(CRole* r,int spell){const auto* skill=data::FindSpell(spell);if(!skill)return true;if(!r||!Unlocked(r)||!effects::Ready())return false;const auto& s=Progress(r);const auto* p=Params(r,spell);return p&&s.active==skill->id&&s.wp>=p->wp&&s.skills[skill->id-1].cooldownUntil<=CGameWorld::GetInstance().GetGameTime();}
void Prepare(CCharacter* c,CSpell* spell){auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(!r||!spell||CopySpell(c,spell))return;if(const auto* p=Params(r,spell->GetID()))spell->SetAttr(satSelfCoolDown,p->cooldown);}
void AdjustCost(CCharacter* c,CSpell* spell,int& mp){
 auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(!r||!spell||mp<=0||CopySpell(c,spell)||spell->GetAttr(satCastType)==spctSubSpell)return;
 auto* p=Mingwu(r,1003);if(!p||!Assigned(r,1003,Family(spell->GetID())))return;const int serial=static_cast<CSpellInstance*>(spell)->GetSpellSerial();
 auto it=costs.find(spell);if(it==costs.end()||it->second.owner.ptr!=r||!Live(it->second.owner)||it->second.serial!=serial||it->second.started!=static_cast<CSpellInstance*>(spell)->GetStartFrm()||Now()>=it->second.until){
  Cost value{Bound(r),spell,spell->GetID(),serial,static_cast<CSpellInstance*>(spell)->GetStartFrm(),Now()+Ms(60000),-X(p,2),ReadyGate(r,1003)&&Roll(X(p,1))};it=costs.insert_or_assign(spell,value).first;
 }
 if(it->second.proc)mp=(std::max)(0,mp-it->second.reduction);
}
void Committed(CCharacter* c,CSpell* spell){
 auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(!r||!spell||CopySpell(c,spell)||spell->GetAttr(satCastType)==spctSubSpell)return;auto* inst=static_cast<CSpellInstance*>(spell);auto& local=Get(r);
 // Auto-repeat can reuse the same 8-bit serial across distinct casts.
 if(local.lastStart==inst->GetStartFrm()&&local.lastSpell==spell->GetID()&&
    local.lastSerial==inst->GetSpellSerial()&&local.lastCast==inst->GetCastSerial())return;
 local.lastStart=inst->GetStartFrm();local.lastSpell=spell->GetID();
 local.lastSerial=inst->GetSpellSerial();local.lastCast=inst->GetCastSerial();
 if(const auto* def=data::FindSpell(spell->GetID())){
  if(!CanCast(r,spell->GetID()))return;
  if(spell->GetID()==4803&&!cqyh::wushuang_sword::Cast(r,Level(r,4803)))return;
  const auto* p=Params(r,spell->GetID());Progress(r).skills[def->id-1].cooldownUntil=CGameWorld::GetInstance().GetGameTime()+unsigned((p->cooldown+999)/1000);AddWP(r,-p->wp);effects::Cast(r,spell->GetID());CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
 }
 auto cost=costs.find(spell);if(cost!=costs.end()){if(cost->second.owner.ptr==r&&cost->second.proc){if(auto* p=Mingwu(r,1003);p&&Gate(r,1003,X(p,3))&&X(p,5)){auto& b=Set(r,r,4806,1,X(p,4));b.reduction=-X(p,5);}}costs.erase(cost);}
 // A registered attack (e.g. 1036) may re-arm while idle. Only its
 // actual attack (1433) should trigger empowered on-cast effects.
 if(spell->GetAttr(satCastType)==spctSwitch&&r->GetClass()==0){
  switch(spell->GetID()){
   case 1033:case 1034:case 1036:case 1038:case 1042:case 1043:case 1049:case 1050:case 1051:return;
  }
 }
 if(auto* p=Mingwu(r,2003);p&&Assigned(r,2003,Family(spell->GetID()))){Set(r,r,4808,2,10000).resistance=X(p,1);if(X(p,2)&&Gate(r,2003,30000))Set(r,r,48080,2,X(p,2)).resistance=X(p,3);}
 if(auto* p=Mingwu(r,3002);p&&Assigned(r,3002,Family(spell->GetID()))){auto& b=Set(r,r,4814,3,X(p,4));b.holyDefLow=X(p,1);b.holyDefHigh=X(p,2);if(Progress(r).ActiveMingwuLevel(3002)>=10&&Gate(r,3002,X(p,5)))Speed(r,48140,3,X(p,6),-X(p,3));}
 if(auto* p=Mingwu(r,4002);p&&Assigned(r,4002,Family(spell->GetID()))&&Gate(r,4002,30000)){auto& b=Set(r,r,4811,4,X(p,1),{{catPhyDef,X(p,3)},{catMaxPhyDef,X(p,3)},{catMagDef,X(p,3)},{catMaxMagDef,X(p,3)}});b.shield=X(p,2);}
}
void CreatedBullet(CBullet* b,CCharacter* c){if(creating&&c==creating->source.ptr&&b&&b->GetSpellID()==creating->spell)copies[b]=*creating;}
void ResetBullet(CBullet* b){copies.erase(b);}
long long AttackValue(CBullet* b,long long original){auto i=copies.find(b);return i!=copies.end()&&Live(i->second.source)&&Live(i->second.target)&&i->second.target.ptr==b->GetTarget()?i->second.raw:original;}
bool IsCopy(CBullet* b){return CopyBullet(b);}
bool IsCopySpell(CCharacter* c,CSpell* s){return CopySpell(c,s);}
void Dodge(CBullet* b){if(!b||CopyBullet(b))return;auto* t=b->GetTarget();auto* r=Player(t)?static_cast<CRole*>(t):nullptr;if(auto* shield=Own(r,48010);shield&&Roll(shield->dodge))b->GetEffectFlag().SetFlag(sfbDodge);
 if(b->GetEffectFlag().CheckFlag(sfbDodge)){auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* owner=Player(c)?static_cast<CRole*>(c):nullptr;if(auto* p=Mingwu(owner,3003);p&&X(p,4)&&Gate(owner,3003,X(p,5)))Set(owner,owner,4815,3,X(p,4),{{catAccurate,X(p,2)},{catAccurate,X(p,3),true}});}
}
int Defense(CBullet* b,int value){if(!b||CopyBullet(b))return value;auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Player(c)?static_cast<CRole*>(c):nullptr;auto* p=Mingwu(r,3001);if(!p||!Assigned(r,3001,Source(b)))return value;
 int flat=X(p,1),rate=0;if(X(p,2)&&Roll(X(p,2))&&Gate(r,3001,X(p,5))){Set(r,r,4813,3,X(p,4));}
 if(Own(r,4813)){flat+=X(p,6);if(b->GetSpellAttr(satAttackType)==spatPhy||b->GetSpellAttr(satAttackType)==spatStab||b->GetSpellAttr(satAttackType)==spatArchery)rate=X(p,3);}
 return Clamp((INT64(value)-flat)*(10000-std::clamp(rate,0,10000))/10000);
}
int HolyComponent(CCharacter* c,CCharacter* target,int value){auto* r=Owner(c);auto* defender=Player(target)?static_cast<CRole*>(target):nullptr;int low=0,high=0,defLow=0,defHigh=0;
 for(const auto& at:buffs){const auto& b=at.second;if(!Valid(b))continue;if(b.target.ptr==r){low+=b.holyLow;high+=b.holyHigh;}if(b.target.ptr==defender){defLow+=b.holyDefLow;defHigh+=b.holyDefHigh;}}
 return Clamp(INT64(value)+(high?RandomRange(low,high):0)-(defHigh?RandomRange(defLow,defHigh):0));
}
int Leech(CBullet* bullet,int hp){auto* c=bullet?bullet->GetTarget():nullptr;auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(auto* b=Own(r,4802))return Clamp(INT64(hp)*(10000-std::clamp(b->leechResist,0,10000))/10000);return hp;}
void Outgoing(CBullet* b){
 if(!b||CopyBullet(b)||cqyh::excellent::IsCopy(b))return;auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Owner(c);auto* target=b->GetTarget();if(!Enemy(r,target))return;INT64 value=b->GetEffectValue();if(value<=0)return;
 const bool own=c==r;for(int m:{1001,2001,4001})if(auto* p=Mingwu(r,m);p&&Assigned(r,m,Source(b))&&(m==2001||Wild(target))){value+=ExtraScale(b,RandomRange(X(p,1),X(p,2)),m==4001);}
 if(own){if(auto* p=Mingwu(r,1001);p&&Assigned(r,1001,Source(b))&&Wild(target)&&Roll(X(p,3))&&Gate(r,1001,3000))value+=ExtraScale(b,X(p,4));
 if(auto* p=Mingwu(r,2001);p&&Assigned(r,2001,Source(b))&&Roll(X(p,3))&&X(p,4)&&Gate(r,2001,X(p,5)))Speed(r,4807,2,X(p,4),10000*B("StrideSpeedBasisPoints")/(10000+B("StrideSpeedBasisPoints")));
 if(auto* p=Mingwu(r,5003);p&&Assigned(r,5003,Source(b))&&Roll(X(p,1)))value+=X(p,2);
 if(auto* p=Mingwu(r,5003);p&&Source(b)>0&&Progress(r).BoundSpell(5003)>0&&X(p,4)>0&&X(p,4)<10000&&X(p,3)&&Roll(X(p,3))&&Gate(r,5003,30000)){
  auto& slow=Set(r,target,4844,5,5000,{{catWalkSpeed,10000*X(p,4)/(10000-X(p,4)),true},{catRunSpeed,10000*X(p,4)/(10000-X(p,4)),true}});slow.slow=1;target->IncControlCount(cclSlowed);
 }}
 if(auto* p=Mingwu(r,4001);p&&Assigned(r,4001,Source(b))&&Roll(X(p,3))&&Gate(r,4001,30000))Set(r,target,4810,4,B("MarkDurationMs"));
 const auto mark=buffs.find({r->GetObjID(),4810,target->GetObjID()});if(mark!=buffs.end()&&Valid(mark->second))if(auto* p=Mingwu(r,4001))value+=ExtraScale(b,X(p,4),true);
 b->SetEffectValue(Clamp(value));
}
void Incoming(CBullet* b){
 if(!b)return;auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* target=b->GetTarget();auto* r=Player(target)?static_cast<CRole*>(target):nullptr;if(!r)return;INT64 value=b->GetEffectValue();if(value<=0)return;
 if(auto* p=Mingwu(r,2002);p&&X(p,2)&&value>=X(p,2)&&Gate(r,2002,X(p,6)))Set(r,r,4809,2,X(p,5),{{catMaxHp,X(p,3),true},{catMaxHp,X(p,4)}});
 if(auto* p=Params(r,4835);p&&Own(r,4835)&&Level(r,4835)>=10&&value*10000>=INT64(r->GetAttr(catMaxHp))*B("DragonSoulHighHitBasisPoints")&&Gate(r,4835,2000))value=value*(100-X(p,2))/100;
 for(auto& at:buffs){auto& x=at.second;if(x.target.ptr!=r||!Valid(x))continue;
  if(x.semantic==4801&&Owner(c))value=(std::max)(INT64(0),value*(10000-std::clamp(x.reduction,0,10000))/10000-x.flat);
  else if(x.semantic==4806&&Wild(c)&&static_cast<CNpc*>(c)->GetQuality()<nqBoss)value=value*(10000-std::clamp(x.reduction,0,10000))/10000;
  if(x.resistance)value=value*(10000-std::clamp(x.resistance,0,10000))/10000;
  if(x.shield>0){
   const int used=int((std::min)(value,INT64(x.shield)));x.shield-=used;value-=used;
   if(!x.shield&&x.semantic==4811)x.until=Now();
  }
 }
 b->SetEffectValue(cqyh::wushuang_sword::Incoming(r,Clamp(value)));
}
void AfterHit(CBullet* b,int damage){
 if(!b||damage<=0||CopyBullet(b)||cqyh::excellent::IsCopy(b))return;auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Owner(c);auto* target=b->GetTarget();
 if(r&&!r->IsDead()&&target){const auto mark=buffs.find({r->GetObjID(),4810,target->GetObjID()});if(mark!=buffs.end()&&Valid(mark->second))if(auto* p=Mingwu(r,4001))r->ChangeHp(X(p,5),cdrSpell);}
 auto* victim=Player(target)?static_cast<CRole*>(target):nullptr;if(auto* p=Mingwu(victim,5002);p&&X(p,2)&&victim->GetHp()*2<victim->GetAttr(catMaxHp)&&Gate(victim,5002,B("SweetRainCooldownMs")))Speed(victim,4837,5,X(p,2),-X(p,3));
}
void Killed(CRole* r,CCharacter* target){if(!r||r->IsDead()||!target||!Unlocked(r))return;const bool wild=Wild(target);
 if(auto* p=Mingwu(r,1002);p&&wild&&Roll(X(p,2))&&Gate(r,1002,X(p,4)))r->ChangeHp(X(p,3),cdrSpell);
 if(auto* p=Mingwu(r,3004);p&&X(p,2)&&Gate(r,3004,X(p,3)))AddWP(r,X(p,2));
 if(auto* p=Mingwu(r,4003);p&&wild&&Progress(r).ActiveMingwuLevel(4003)>=10&&Roll(3000)&&Gate(r,4003,30000)){auto& b=Set(r,r,4812,4,B("SupremeHolyDurationMs"));b.holyLow=X(p,4);b.holyHigh=X(p,3);}
}
void ControlApplied(CCharacter* target,int type,CAuraInstance* explicitAura){if(!target)return;auto* aura=explicitAura?explicitAura:target->GetPendingAura();if(type==cclSlowed&&aura)slows[aura]={Bound(target),aura->GetID()};auto* r=Player(target)?static_cast<CRole*>(target):nullptr;if(!r||r->IsDead()||(type!=cclSlowed&&type!=cclFreeze))return;
 if(auto* p=Mingwu(r,5001);p&&Gate(r,5001,30000)){Set(r,r,4836,5,B("GoldenArmorDurationMs"),{{catMaxPhyDef,X(p,2)},{catMaxMagDef,X(p,2)}});if(X(p,3))Set(r,r,48360,5,3000).resistance=X(p,3);}
}
void AuraRemoved(CAuraInstance* aura,CCharacter*){slows.erase(aura);}

namespace effects {
bool Ready(){for(auto skill:data::Skills)if(!CSpellConfig::GetInstance().FindSpellTemplate(skill.spell,1,0))return false;return cqyh::wushuang_sword::Ready();}
void Refresh(CRole* r){
 if(!r)return;auto& s=Get(r);auto& state=Progress(r);const int active=Unlocked(r)?state.active:0,level=active?state.skills[active-1].level:0;
 if(s.active==active&&s.level==level&&s.scene==r->GetScene())return;
 for(auto x:s.passive)Apply(r,x,-1);s.passive.clear();s.meteorRemaining=0;s.active=active;s.level=level;s.scene=r->GetScene();s.supremeNext=Now()+Ms(B("SupremePeriodMs"));s.waterNext=Now()+Ms(20000);s.nextSecond=Now()+Ms(1000);
 for(int id:{1002,2002,3003,5002})if(auto* p=Mingwu(r,id);p&&X(p,1))s.passive.push_back({catMaxHp,X(p,1)});
 for(auto x:s.passive)Apply(r,x,1);
 for(auto it=buffs.begin();it!=buffs.end();)if(it->second.source.ptr==r&&!Valid(it->second)){Undo(it->second);it=buffs.erase(it);}else ++it;
 cqyh::wushuang_sword::Forget(r);
}
void Cast(CRole* r,int spell){
 // Committed already debited WP and wrote the cooldown; only identity is
 // rechecked here, not the now-reduced resource a second time.
 const auto* row=data::FindSpell(spell);if(!r||!row||Progress(r).active!=row->id||!Level(r,spell))return;
 const auto* p=Params(r,spell);if(!p)return;const int level=Level(r,spell);auto& s=Get(r);
 switch(spell){case 4800:{
  const int interval=B("MeteorWaveIntervalMs");
  s.meteorLevel=level;
  s.meteorRemaining=std::clamp((X(p,1)+interval-1)/interval,1,50);
  s.meteorNext=Now();
  Set(r,r,4800,1,X(p,1));
  break;
 }
 case 4801:{auto& shield=Set(r,r,4801,2,X(p,3));shield.reduction=-X(p,1);shield.flat=-X(p,2);Set(r,r,48010,2,X(p,4)).dodge=B("ShieldDodgeBasisPoints");s.dispelNext=Now();break;}
 case 4802:{auto& buff=Set(r,r,4802,3,X(p,8),{{catMaxHp,X(p,2)},{catDmgEnhance,X(p,1)*100}});if(level>=10)buff.leechResist=10000;if(level>=20)buff.holyLow=buff.holyHigh=X(p,4);if(level>=30){Change lo{MainMin(r->GetClass()),X(p,5)},hi{MainMax(r->GetClass()),X(p,5)};buff.changes.push_back(lo);buff.changes.push_back(hi);Apply(r,lo,1);Apply(r,hi,1);}break;}
 case 4803:Set(r,r,4803,4,2000);break;
 case 4835:{s.nextSecond=Now()+Ms(1000);auto& buff=Set(r,r,4835,5,X(p,3),{{catMaxHp,X(p,1)}});if(level>=30)buff.holyHigh=Clamp(INT64(r->GetAttr(catMaxHp))*B("DragonSoulHolyBasisPoints")/10000);break;}
 }
}
void Tick(CRole* r){if(!r)return;Refresh(r);auto& s=Get(r);
 for(auto it=buffs.begin();it!=buffs.end();)if(it->second.source.ptr==r&&!Valid(it->second)){Undo(it->second);it=buffs.erase(it);}else ++it;
 for(auto it=costs.begin();it!=costs.end();)if(it->second.owner.ptr==r&&(!Live(it->second.owner)||it->second.until<=Now()))it=costs.erase(it);else ++it;
 if(r->IsDead()||!Unlocked(r)){s.meteorRemaining=0;cqyh::wushuang_sword::Forget(r);return;}
 if(s.meteorRemaining&&!Own(r,4800))s.meteorRemaining=0;
 if(s.meteorRemaining&&Now()>=s.meteorNext){--s.meteorRemaining;s.meteorNext+=Ms(B("MeteorWaveIntervalMs"));Meteor(r,s.meteorLevel);}
 if(Own(r,4801)&&Level(r,4801)>=10&&Now()>=s.dispelNext){s.dispelNext=Now()+Ms(B("ShieldDispelIntervalMs"));ClearSlow(r);}
 if(Now()>=s.nextSecond){s.nextSecond=Now()+Ms(1000);if(Own(r,4835)&&Level(r,4835)>=20)r->ChangeHp(Clamp(INT64(r->GetAttr(catMaxHp))*B("DragonSoulHealBasisPoints")/10000),cdrSpell);}
 if(auto* p=Mingwu(r,4003);p&&Now()>=s.supremeNext){s.supremeNext=Now()+Ms(B("SupremePeriodMs"));r->CreditPassiveExtraExp(X(p,1));AddWP(r,X(p,2));}
 if(auto* p=Mingwu(r,5004);p&&X(p,3)&&Now()>=s.waterNext){s.waterNext=Now()+Ms(X(p,2));AddWP(r,X(p,3));}
 cqyh::wushuang_sword::Tick(r);
}
void Forget(CRole* r){if(!r)return;for(auto it=buffs.begin();it!=buffs.end();)if(it->second.source.ptr==r||it->second.target.ptr==r){Undo(it->second);it=buffs.erase(it);}else ++it;
 auto i=locals.find(r->GetObjID());if(i!=locals.end()&&i->second.owner==r){for(auto c:i->second.passive)Apply(r,c,-1);locals.erase(i);}for(auto it=costs.begin();it!=costs.end();)if(it->second.owner.ptr==r)it=costs.erase(it);else ++it;
 for(auto it=slows.begin();it!=slows.end();)if(it->second.first.ptr==r)it=slows.erase(it);else ++it;cqyh::wushuang_sword::Forget(r);
}
}
}
