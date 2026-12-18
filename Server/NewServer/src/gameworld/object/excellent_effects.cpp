#include "stdafx.h"
#include "ws_wushuang_runtime.h"
#include "excellent_effects.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "item.h"
#include "game_world.h"
#include "scene.h"
#include "spell.h"
#include "spell_instance.h"
#include "spell_bullet.h"
#include "spell_config.h"
#include "target_scanner.h"
#include "aura_instance.h"
#include "message_handler.h"
#include "attr_modifier.h"
#include "mount_effects.h"
#include <map>
#include <set>
#include <array>
#include <tuple>
#include <vector>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <cstring>

namespace cqyh::excellent {
namespace {
#include "excellent_catalog.generated.h"
const CatalogEntry* Entry(int id){auto a=std::lower_bound(std::begin(Catalog),std::end(Catalog),id,[](const auto& a,int b){return a.id<b;});return a!=std::end(Catalog)&&a->id==id?a:nullptr;}
int Frame(){return int(CGameWorld::GetInstance().GetGameFrame());}
int Clamp(INT64 n){return int(std::clamp<INT64>(n,0,2147483647));}
int Ms(int n){return CONVERT_TIME(n);}
bool Roll(int n){return n>0&&g_Random(RATE_MAX)<std::clamp(n,0,10000);}
int Family(int id){while(id>=10000)id/=10;switch(id){
 case 1430:return 1032;case 1431:return 1033;case 1432:return 1034;case 1433:return 1036;case 1434:return 1038;case 1435:return 1042;case 1436:return 1043;case 1437:return 1049;case 1450:return 1050;
 case 1930:return 1531;case 1931:return 1535;case 1932:return 1539;case 1934:return 1541;case 1732:return 1532;case 2143:return 2043;
 case 1600:case 1601:return 1203;case 1602:return 1208;case 1603:case 1604:return 1210;
 case 1219:case 1304:return 1204;case 3217:return 3201;case 3218:return 3207;case 3028:return 3005;case 2059:return 2041;default:return id;}}
CRole* Owner(CCharacter* c){return !c?nullptr:c->GetObjType()==otRole?static_cast<CRole*>(c):c->GetHostID()?CGameWorld::GetInstance().FindRole(c->GetHostID()):nullptr;}
bool Player(CCharacter* c){return c&&c->GetObjType()==otRole;}
bool Enemy(CRole* r,CCharacter* c){return r&&c&&r!=c&&r->GetState()==rsPlaying&&!r->IsLoading()&&!r->IsDead()&&!c->IsDead()&&!c->IsDeleteSelf()&&r->GetScene()&&r->GetScene()==c->GetScene()&&r->CanAttack(c);}
const std::map<std::string,int>& Policies(){static auto p=[](){std::map<std::string,int> v{{"ThunderAttackSpeedDurationMs",5000},{"ShadowDeathHealMaxHpRateScale",10000},{"LightningAreaRadiusGrids",3},{"MindCurseAreaRadiusGrids",3}};
 std::ifstream f("commonconfig/setting/excellent_effect_balance.txt");std::string line,key,extra;int n=0;
 while(std::getline(f,line)){if(line.empty()||line[0]=='#')continue;std::istringstream s(line);if(!(s>>key>>n)||s>>extra||!v.count(key)||n<1||n>60000)continue;
  if((key=="LightningAreaRadiusGrids"||key=="MindCurseAreaRadiusGrids")&&n>10)continue;v[key]=n;}return v;}();return p;}
int Policy(const char* key){return Policies().at(key);}
struct Bind{CCharacter* ptr{};UINT32 id{},session{};};
Bind Bound(CCharacter* c){return {c,c?c->GetObjID():0,Player(c)?static_cast<CRole*>(c)->GetSessionID():0};}
bool Live(const Bind& b){auto* c=CGameWorld::GetInstance().FindValidCharacter(b.id);return c&&c==b.ptr&&(!b.session||(Player(c)&&static_cast<CRole*>(c)->GetSessionID()==b.session));}
struct State{CRole* owner{};UINT32 session{};std::array<std::array<INT64,6>,7> values{};
 std::map<std::tuple<UINT64,int,int,int>,int> equipped;
 std::map<std::pair<int,UINT32>,int> gates;
 // Display is owner/session-bound by State and refreshed only after a successful send.
 std::array<int,6> displayValues{};CScene* displayScene{};int displayClass=-1;bool displaySent=false;
 int lastSpell=-1,lastSerial=-1,lastCast=-1;int crystalSpell=-1,crystalSerial=-1,crystalCast=-1;bool preserve=false;
};
auto& states=*new std::map<UINT32,State>();
State* Existing(CRole* r){if(!r)return nullptr;auto i=states.find(r->GetObjID());return i!=states.end()&&i->second.owner==r&&i->second.session==r->GetSessionID()?&i->second:nullptr;}
State& Get(CRole* r){auto& s=states[r->GetObjID()];if(s.owner!=r||s.session!=r->GetSessionID())s=State{};s.owner=r;s.session=r->GetSessionID();return s;}
int Value(CRole* r,int group){auto* s=Existing(r);const int cls=r?r->GetClass():-1;return s&&cls>=0&&cls<7&&group>=1&&group<=6?Clamp(s->values[cls][group-1]):0;}
bool Gate(CRole* r,int semantic,int duration,UINT32 actor=0){auto& s=Get(r);auto& ready=s.gates[{semantic,actor}];if(Frame()<ready)return false;ready=Frame()+Ms(duration);return true;}
bool ReadyGate(CRole* r,int semantic,UINT32 actor=0){auto* s=Existing(r);if(!s)return false;auto i=s->gates.find({semantic,actor});return i==s->gates.end()||Frame()>=i->second;}
CAuraInstance* Aura(CCharacter* c,std::initializer_list<int> ids,UINT32 caster=0){if(!c)return nullptr;for(int id:ids)for(int type=auetNone;type<auetTotal;++type){auto* a=c->GetAuraList().BeginAura(type);while((a=c->GetAuraList().NextAura(type,a))!=nullptr)if(!a->NeedRemove()&&a->GetID()==id&&(!caster||a->GetCasterID()==caster))return a;}return nullptr;}
struct Change{int attr,value;bool percent;};
struct Buff{Bind source,target;CScene* scene{};int semantic{},group{},until{},flat{},reduction{},holy{},holyDefense{},magResistRate{};std::vector<Change> changes;CAuraInstance* proxy{};int proxyID{};};
auto& buffs=*new std::map<std::tuple<UINT32,int,UINT32>,Buff>();
using BuffKey=std::tuple<UINT32,int,UINT32>;
auto& proxyLinks=*new std::map<CAuraInstance*,BuffKey>();
auto& magicLinks=*new std::map<UINT32,std::set<BuffKey>>();
void Undo(const Buff& b){if(b.proxy)proxyLinks.erase(b.proxy);if(b.magResistRate){auto i=magicLinks.find(b.target.id);if(i!=magicLinks.end()){i->second.erase({b.source.id,b.semantic,b.target.id});if(i->second.empty())magicLinks.erase(i);}}if(!Live(b.target))return;for(const auto& c:b.changes)if(c.percent)b.target.ptr->GetAttrList().AddAttrB(b.target.ptr,c.attr,-c.value);else b.target.ptr->GetAttrList().AddAttrA(b.target.ptr,c.attr,-c.value);}
bool ValidBuff(const Buff& b){return Live(b.source)&&Live(b.target)&&!b.source.ptr->IsDead()&&!b.target.ptr->IsDead()&&static_cast<CRole*>(b.source.ptr)->GetClass()==(b.semantic-63000)/100&&b.source.ptr->GetScene()==b.scene&&b.target.ptr->GetScene()==b.scene&&(b.proxy?(!b.proxy->NeedRemove()&&b.proxy->GetID()==b.proxyID&&b.proxy->GetCasterID()==b.source.id):Frame()<b.until)&&Value(static_cast<CRole*>(b.source.ptr),b.group)>0;}
int Proxy(int semantic,int holyDefense){switch(semantic){case 63010:return 10305;case 63020:return 10468;case 63120:return 25406;case 63200:return 15327;case 63210:return 15393;case 63240:return 15406;case 63510:return 12074;case 63550:return holyDefense?12066:12065;case 63630:return 32147;default:return 0;}}
bool SetBuff(CRole* r,CCharacter* target,int semantic,int group,int duration,std::vector<Change> changes={},int flat=0,int reduction=0,int holy=0,int holyDefense=0,int magicRate=0){
 if(!r||!target||duration<=0||!Live(Bound(target)))return false;const int proxyID=Proxy(semantic,holyDefense);CAuraInstance* proxy=nullptr;
 if(proxyID){auto* data=CSpellConfig::GetInstance().FindAuraTemplate(proxyID);if(!data)return false;ExtraParam params{};params.m_nX[0]=Value(r,group);proxy=target->AppendAura(data,r,r->GetObjID(),&params,Ms(duration),1,0,0);if(!proxy)return false;}
 const auto key=std::make_tuple(r->GetObjID(),semantic,target->GetObjID());auto old=buffs.find(key);if(old!=buffs.end()){Undo(old->second);buffs.erase(old);}
 Buff b{Bound(r),Bound(target),r->GetScene(),semantic,group,Frame()+Ms(duration),flat,reduction,holy,holyDefense,magicRate,std::move(changes)};
 b.proxy=proxy;b.proxyID=proxyID;if(proxy)proxyLinks[proxy]=key;if(magicRate)magicLinks[target->GetObjID()].insert(key);
 for(const auto& c:b.changes)if(c.percent)target->GetAttrList().AddAttrB(target,c.attr,c.value);else target->GetAttrList().AddAttrA(target,c.attr,c.value);buffs.emplace(key,std::move(b));return true;
}
const Buff* OwnBuff(CRole* r,int semantic){if(!r)return nullptr;auto i=buffs.find({r->GetObjID(),semantic,r->GetObjID()});return i!=buffs.end()&&ValidBuff(i->second)?&i->second:nullptr;}
int AttackSpeedAmount(CRole* r,int applied){const INT64 base=INT64(r->GetAttrList().GetAttrBase(catAtkSpeed))+r->GetAttrList().GetAttrA(catAtkSpeed)-applied;const INT64 factor=10000LL+r->GetAttrList().GetAttrB(catAtkSpeed);int wanted=0;if(factor<=0)return 0;for(int n=1;n<=3;++n)if((base+n)*factor/10000<=5)wanted=n;return wanted;}
int Modifier(void* object,BOOL rollback,int cls,int group,int value,void*){
 auto* c=static_cast<CCharacter*>(object);if(!Player(c))return mrcFalse;auto* r=static_cast<CRole*>(c);auto* item=r->GetPendingItem();if(!item||!item->m_iteminfo.m_llGuid)return mrcFalse;
 // Native rollback negates all three parameters before invoking the callback.
 if(rollback){if(cls>0||cls<-6||group>-1||group<-6||value>=0||value<-10000000)return mrcError;cls=-cls;group=-group;value=-value;}if(cls<0||cls>=7||group<1||group>6||value<=0)return mrcError;
 const auto found=std::find_if(std::begin(Catalog),std::end(Catalog),[&](auto e){return e.cls==cls&&e.group==group&&e.value==value;});if(found==std::end(Catalog)||!ReadyAttribute(found->id))return mrcError;
 auto& s=Get(r);const auto key=std::make_tuple(item->m_iteminfo.m_llGuid,cls,group,value);auto i=s.equipped.find(key);
 if(rollback){if(i==s.equipped.end()||i->second<=0)return mrcFalse;--i->second;s.values[cls][group-1]-=value;if(!i->second)s.equipped.erase(i);}
 else{++s.equipped[key];s.values[cls][group-1]+=value;}if(rollback)Tick(r);return mrcTrue;
}
void Cooldown(CRole* r,int family,int ms,bool reset=false){
 std::set<int> keys{MakeCoolDownID(COOLDOWN_SPELL,family)};if(auto* skill=r->GetSpellBook().GetMainSpell(family))for(int i=0;i<skill->GetData()->m_nCdGrpCount;++i)keys.insert(MakeCoolDownID(COOLDOWN_GROUP,skill->GetData()->m_CdGrp[i].m_nCdGrpID));
 for(int key:keys){const int old=(std::max)(0,r->GetCoolDown().GetRemainFrm(key));if(!old)continue;const int next=reset?0:(std::max)(0,old-Ms(ms));if(r->GetCoolDown().ChangeRemainFrm(key,next-old))CCliMessageHandler::GetInstance().DoAddCooldown(r,key,next);}
}
struct Extra {Bind owner,target;int source{},raw{},attack{},type{},rate=10000;};
auto& copies=*new std::map<CBullet*,Extra>();
auto& shieldHits=*new std::map<CBullet*,Bind>();
thread_local const Extra* creating=nullptr;
bool CopySpell(CCharacter* c,CSpell* s){return creating&&c&&s&&creating->owner.ptr==c&&creating->source==s->GetID();}
void ExtraHit(CRole* r,CCharacter* target,int source,int raw,int attack,int type=betDamage,int rate=10000){
 if(!r||!target||raw<=0||r->IsDead()||r->GetScene()!=target->GetScene()||target->IsDead())return;if(type==betDamage&&!Enemy(r,target))return;
 CSpell* base=r->GetSpellBook().GetMainSpell(source);if(!base)base=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(source,0,0);if(!base)return;
 CSpellCopy copy;base->CopyTo(&copy);copy.SetAttr(satCastType,spctSubSpell);std::memset(copy.GetData()->m_ExCastPoint,0,sizeof(copy.GetData()->m_ExCastPoint));
 copy.SetAttr(satAttackType,attack);copy.SetAttr(satJudgeType,spjtDirectly);copy.SetAttr(satLockType,spltObject);copy.SetAttr(satTargetRelationship,type==betHeal?3:4);copy.SetAttr(satTargetCheckNode,0);
 copy.SetAttr(satBeforeRoll,0);copy.SetAttr(satAfterRoll,0);copy.SetAttr(satBeforeEffect,0);copy.SetAttr(satAfterEffect,0);copy.SetAttr(satOnCreateBullet,0);copy.SetAttr(satTrigEvent,0);
 for(int attr:{satInitialCostValue,satInitialCostValuePct,satDurativeCostValue,satDurativeCostValuePct,satModifierCostValue,satModifierCostValuePct,satItemCostID,satItemCostCount,satDuraCost,satSelfCoolDown,satPrepareTimeMin,satPrepareTimeMax,satHardTime,satBaseStiffTime})copy.SetAttr(attr,0);
 copy.SetAttr(satCoolDownTriggerType,spcdtOnPrepare);copy.GetData()->m_nCdGrpCount=0;copy.SetAttr(satMaxGrids,1000);copy.SetAttr(satIgnoreObstacle,1);copy.SetAttr(satAffectedByNpcParam,0);copy.SetAttr(satSpeed,0);
 Extra extra{Bound(r),Bound(target),source,raw,attack,type,rate};struct Scope{const Extra* old;Scope(const Extra& e):old(creating){creating=&e;}~Scope(){creating=old;}}scope(extra);
 // Use the scanner's native bullet producer directly. Init leaves the native
 // cast/effect serials untouched; there is no DoEffect, OnCast, WS96, resource,
 // durability, cooldown or manual-action transition on this proc path.
 CSpellInstance instance;if(instance.Init(&copy,r,r->GetObjID(),Frame(),r->GetX(),r->GetY(),r->GetZ())!=errSuccess)return;
 if(!instance.GetScanner().Init(r,&copy,r->GetFaceDirection()))return;instance.GetScanner().SetCenterPt(r->GetX(),r->GetY(),r->GetZ());instance.GetScanner().SetTargetPt(target->GetX(),target->GetY(),target->GetZ());
 if(r->CheckTarget(&instance,target)!=errSuccess)return;instance.GetScanner().LockTarget(target);const auto previousTarget=r->GetLastTargetID();instance.GetScanner().DoSingleBullet(&instance,r,target,r,type,TRUE);r->SetLastTargetID(previousTarget);
}
int Attack(CRole* r,int low,int high){const int a=(std::max)(0,r->GetAttr(low)),b=(std::max)(a,r->GetAttr(high));const INT64 width=INT64(b)-a+1;return Clamp(INT64(a)+g_Random((std::min)(width,INT64(2147483647))));}
int ClassAttack(CRole* r){const int lo[]={catPhyAtk,catMagAtk,catStabAtk,catArcheryAtk,catTaoAtk,catPhyAtk,catMagAtk};const int hi[]={catMaxPhyAtk,catMaxMagAtk,catMaxStabAtk,catMaxArcheryAtk,catMaxTaoAtk,catMaxPhyAtk,catMaxMagAtk};const int c=r->GetClass();return c>=0&&c<7?Attack(r,lo[c],hi[c]):0;}
struct Dot {Bind owner,target;CScene* scene{};int group{},source{},rate{},flat{},next{},remaining{};CAuraInstance* proxy{};};
auto& dots=*new std::map<std::pair<UINT32,UINT32>,Dot>();
struct Army {Bind owner;CAuraInstance* aura{};int id{},spell{},level{},remain{},captured{},stacks{},extended{};ExtraParam params{};};
auto& armies=*new std::map<UINT32,Army>();
auto& healEnjoyed=*new std::map<UINT32,std::pair<Bind,int>>();
std::vector<CCharacter*> Area(CRole* r,CCharacter* primary,int source,int grids){
 std::vector<CCharacter*> out;if(!r||!primary||!primary->GetRegion())return out;auto* base=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(source,0,0);if(!base)return out;
 CSpellCopy shape;base->CopyTo(&shape);shape.SetAttr(satRangeType,sprtCircle);shape.SetAttr(satRangeParam1,grids*int(GRID_WIDTH/POINT_PER_CM));shape.SetAttr(satTargetRelationship,4);shape.SetAttr(satTargetObjType,3);shape.SetAttr(satMaxTargetCount,MAX_SPELL_TARGET_COUNT);shape.SetAttr(satIgnoreTargetRadius,1);shape.SetAttr(satUseWeaponRange,0);
 CTargetScanner scan;if(!scan.Init(r,&shape,r->GetFaceDirection()))return out;scan.SetCenterPt(primary->GetX(),primary->GetY(),primary->GetZ());scan.SetTargetPt(primary->GetX(),primary->GetY(),primary->GetZ());if(!scan.Scan(primary->GetRegion(),r))return out;
 scan.BeginTarget();while(auto* t=scan.NextTarget()){auto* c=CGameWorld::GetInstance().FindValidCharacter(t->dwTargetID);if(!Enemy(r,c)||r->CheckTarget(c,shape.GetAttr(satTargetObjType),shape.GetAttr(satTargetRelationship),shape.GetAttr(satTargetStance),FALSE,0)!=errSuccess)continue;
  const INT64 dx=c->GetX()-primary->GetX(),dy=c->GetY()-primary->GetY(),radius=INT64(grids)*GRID_WIDTH;if(dx*dx+dy*dy>radius*radius)continue;out.push_back(c);if(out.size()>=MAX_SPELL_TARGET_COUNT)break;}return out;
}
void ExtendArmy(CRole* r){if(!Roll(Value(r,4)))return;auto i=armies.find(r->GetObjID());if(i==armies.end())return;auto& a=i->second;if(!Live(a.owner)||a.extended>=3)return;
 CAuraInstance* live=Aura(r,{12140,12141,12142,12143},r->GetObjID());
 if(live&&live==a.aura){live->ResetFrm(int(live->GetRemainFrm())+Ms(1000),live->GetIntervalFrm(),TRUE);live->SetStackCount(live->GetStackCount()+1);CCliMessageHandler::GetInstance().DoAuraChange(r,live);++a.extended;}
 else if(a.stacks==1&&Frame()<a.captured+a.remain){auto* data=CSpellConfig::GetInstance().FindAuraTemplate(a.id);if(!data)return;auto* next=r->AppendAura(data,r,r->GetObjID(),&a.params,a.remain-(Frame()-a.captured)+Ms(1000),1,a.spell,a.level);if(next){a.aura=next;++a.extended;}}
}
}

bool ReadyAttribute(int id){const auto* e=Entry(id);if(!e)return false;const int sources[7][6]={{1036,1038,1046,1042,1050,1049},{2539,2550,2540,2535,2533,2557},{1532,1539,1541,1546,1545,1538},{2043,2048,2050,2052,2056,2041},{3003,3024,3010,3002,3008,3007},{1204,1207,1210,1214,0,1206},{3203,3207,3208,3214,3209,3210}};
 const int source=sources[e->cls][e->group-1];if(source&&!CSpellConfig::GetInstance().FindTriggeredSpellTemplate(source,0,0))return false;const int semantic=63000+e->cls*100+(e->group-1)*10;const int proxy=Proxy(semantic,0);if(proxy&&!CSpellConfig::GetInstance().FindAuraTemplate(proxy))return false;if(semantic==63550&&!CSpellConfig::GetInstance().FindAuraTemplate(12066))return false;return true;}
DisplayAmount ForDisplay(CRole* r,int group){using U=DisplayUnit;static constexpr U units[7][6]={{U::Milliseconds,U::Points,U::BasisPoints,U::BasisPoints,U::Milliseconds,U::BasisPoints},{U::BasisPoints,U::Points,U::Points,U::Points,U::BasisPoints,U::Milliseconds},{U::BasisPoints,U::BasisPoints,U::Milliseconds,U::BasisPoints,U::BasisPoints,U::Milliseconds},{U::BasisPoints,U::BasisPoints,U::Points,U::Points,U::BasisPoints,U::Points},{U::Points,U::Milliseconds,U::BasisPoints,U::BasisPoints,U::BasisPoints,U::Points},{U::Points,U::BasisPoints,U::Milliseconds,U::BasisPoints,U::Milliseconds,U::Points},{U::Points,U::BasisPoints,U::BasisPoints,U::BasisPoints,U::BasisPoints,U::BasisPoints}};if(!r||group<1||group>6||r->GetClass()<0||r->GetClass()>=7)return {0,U::Points};return {Value(r,group),units[r->GetClass()][group-1]};}
void FixedDamage(CRole* r,CCharacter* target,int source,int raw,int attack){ExtraHit(r,target,source,raw,attack);}
ModifierFunc* Modifier385(){static ModifierFunc f{Modifier,TRUE};return &f;}
void Tick(CRole* r){if(!r)return;
 // CAB2F0 consumes eight int32 values; D672F0 stores only indices0..5.
 // D6BC10/type13 formats those six values by MMOGameSkillAttrNumType:
 // points unchanged, milliseconds *0.001, basis points *0.01 followed by '%'.
 // Reuse that normal native consumer instead of borrowing ActorAttributes IDs.
 if(r->GetState()==rsPlaying&&!r->IsLoading()&&r->GetSessionID()&&r->GetScene()){
  auto& display=Get(r);std::array<int,6> values{};for(int n=0;n<6;++n)values[n]=ForDisplay(r,n+1).value;
  if(!display.displaySent||display.displayScene!=r->GetScene()||display.displayClass!=r->GetClass()||display.displayValues!=values){
   unsigned char packet[34]{};packet[0]=0xA5;packet[1]=1; // current421; two unused native entries remain zero.
   for(unsigned n=0;n<6;++n){const auto value=static_cast<UINT32>(values[n]);for(unsigned byte=0;byte<4;++byte)packet[2+n*4+byte]=static_cast<unsigned char>(value>>(byte*8));}
   if(CCliMessageHandler::GetInstance().DoWsDragon(r,packet,sizeof(packet))){display.displayValues=values;display.displayScene=r->GetScene();display.displayClass=r->GetClass();display.displaySent=true;}
  }
 }else if(auto* display=Existing(r))display->displaySent=false;
 for(auto i=buffs.lower_bound({r->GetObjID(),0,0});i!=buffs.end()&&std::get<0>(i->first)==r->GetObjID();)if(!ValidBuff(i->second)){const auto old=i->second;i=buffs.erase(i);Undo(old);if(old.proxy&&Live(old.target)&&!old.proxy->NeedRemove())old.target.ptr->RemoveAura(old.proxy,TRUE);}else {if(i->second.semantic==63050)for(auto& c:i->second.changes)if(c.attr==catAtkSpeed){const int wanted=AttackSpeedAmount(r,c.value);if(wanted!=c.value){r->GetAttrList().AddAttrA(r,catAtkSpeed,wanted-c.value);c.value=wanted;}}++i;}
 for(auto i=dots.lower_bound({r->GetObjID(),0});i!=dots.end()&&i->first.first==r->GetObjID();){auto& d=i->second;if(!Live(d.owner)||!Live(d.target)||r->IsDead()||d.target.ptr->IsDead()||r->GetScene()!=d.scene||d.target.ptr->GetScene()!=d.scene||!Value(r,d.group)||!Enemy(r,d.target.ptr)){i=dots.erase(i);continue;}
  if(!d.proxy||d.proxy->NeedRemove()){i=dots.erase(i);continue;}++i;}
 auto* s=Existing(r);if(s&&r->IsDead()){s->gates.clear();s->lastSpell=-1;armies.erase(r->GetObjID());}
}
void Forget(CRole* r){if(!r)return;for(auto i=buffs.lower_bound({r->GetObjID(),0,0});i!=buffs.end()&&std::get<0>(i->first)==r->GetObjID();){const auto old=i->second;i=buffs.erase(i);Undo(old);if(old.proxy&&Live(old.target)&&!old.proxy->NeedRemove())old.target.ptr->RemoveAura(old.proxy,TRUE);}states.erase(r->GetObjID());armies.erase(r->GetObjID());healEnjoyed.erase(r->GetObjID());for(auto i=dots.lower_bound({r->GetObjID(),0});i!=dots.end()&&i->first.first==r->GetObjID();)i=dots.erase(i);}
void Prepare(CCharacter* c,CSpell* spell){auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(!r||!spell||CopySpell(c,spell))return;if(r->GetClass()==clsTaoist&&Family(spell->GetID())==3010&&OwnBuff(r,63420)){spell->SetAttr(satPrepareTimeMin,Clamp(INT64(spell->GetAttr(satPrepareTimeMin))*10000/11500));spell->SetAttr(satPrepareTimeMax,Clamp(INT64(spell->GetAttr(satPrepareTimeMax))*10000/11500));}}
void CooldownWritten(CCharacter* c,CSpell* spell){auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(!r||!spell||CopySpell(c,spell))return;const int f=Family(spell->GetID()),cls=r->GetClass();if(f!=spell->GetID())return;int g=0;
 if(cls==clsWarrior)g=f==1036?1:f==1050?5:0;else if(cls==clsMage&&f==2557)g=6;else if(cls==clsRogue)g=f==1541?3:f==1538?6:0;else if(cls==clsTaoist&&f==3024)g=2;else if(cls==clsSpear&&f==1210)g=3;if(g&&Value(r,g))Cooldown(r,f,Value(r,g));}
void Committed(CCharacter* c,CSpell* spell){auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(!r||!spell||r->IsDead()||CopySpell(c,spell)||Family(spell->GetID())!=spell->GetID()||spell->GetAttr(satCastType)==spctSubSpell)return;auto* inst=static_cast<CSpellInstance*>(spell);auto& s=Get(r);if(s.lastSpell==spell->GetID()&&s.lastSerial==inst->GetSpellSerial())return;s.lastSpell=spell->GetID();s.lastSerial=inst->GetSpellSerial();s.lastCast=inst->GetCastSerial();
 const int f=Family(spell->GetID()),cls=r->GetClass();
 if(cls==clsWarrior&&f==1046&&Roll(Value(r,3)))SetBuff(r,r,63020,3,5000,{{catMaxPhyDef,30,false},{catWalkSpeed,-1600,true},{catRunSpeed,-1600,true}});
 if(cls==clsWarrior&&f==1049&&Roll(Value(r,6))){int applied=0;if(auto* old=OwnBuff(r,63050))for(auto x:old->changes)if(x.attr==catAtkSpeed)applied=x.value;SetBuff(r,r,63050,6,Policy("ThunderAttackSpeedDurationMs"),{{catAtkSpeed,AttackSpeedAmount(r,applied),false}});}
 if(cls==clsMage&&f==2540&&Value(r,3))SetBuff(r,r,63120,3,10000,{{catMagAtk,Value(r,3),false},{catMaxMagAtk,Value(r,3),false}});
 if(cls==clsRogue&&f==1545&&Value(r,5))SetBuff(r,r,63240,5,5000,{},Value(r,5));
 if(cls==clsTaoist&&f==3007&&Value(r,6))SetBuff(r,r,63450,6,30000,{},0,0,Value(r,6));
 if(cls==clsSpear&&f==1207&&Roll(Value(r,2)))SetBuff(r,r,63510,2,5000,{{catWalkSpeed,-1600,true},{catRunSpeed,-1600,true}});
 if(cls==clsSorcerer&&f==3214&&Value(r,4))SetBuff(r,r,63630,4,8000,{},0,Value(r,4));
}
void CreatedBullet(CBullet* b,CCharacter* c){if(b&&creating&&c==creating->owner.ptr&&b->GetSpellID()==creating->source)copies[b]=*creating;}
void ResetBullet(CBullet* b){copies.erase(b);shieldHits.erase(b);}
bool IsCopy(CBullet* b){return copies.count(b)!=0||cqyh::wushuang::IsCopy(b); }
bool IsCopySpell(CCharacter* c,CSpell* s){return CopySpell(c,s)||cqyh::wushuang::IsCopySpell(c,s); }
void BeforeDamage(CBullet* b){if(!b)return;auto* t=b->GetTarget();if(Player(t)&&static_cast<CRole*>(t)->GetClass()==clsMage&&Aura(t,{25350,25351,25352,25353,25354,25355,25356}))shieldHits[b]=Bound(t);auto i=copies.find(b);if(i!=copies.end()){const auto& e=i->second;b->SetX(Live(e.owner)&&Live(e.target)&&b->GetTarget()==e.target.ptr?e.raw:0);}}
void Outgoing(CBullet* b){if(!b||b->GetBulletType()!=betDamage)return;auto copy=copies.find(b);if(copy!=copies.end()){b->SetEffectValue(Clamp(INT64(b->GetEffectValue())*copy->second.rate/10000));return;}auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Owner(c);auto* t=b->GetTarget();if(!r||!t)return;const int cls=r->GetClass(),f=Family(b->GetSpellID());INT64 flat=0;
 if(c==r){if(cls==clsMage&&f==2550)flat+=Value(r,2);if(cls==clsArcher&&f==2050&&t->GetObjType()==otNpc&&!t->GetHostID())flat+=Value(r,3);if(cls==clsSpear&&f==1204)flat+=Value(r,1);if(auto* a=OwnBuff(r,63240))if(Gate(r,63240,1000))flat+=a->flat;}
 else if(c&&c->GetObjType()==otNpc&&c->GetHostID()==r->GetObjID()&&!c->IsDead()){
  auto* n=static_cast<CNpc*>(c);const int type=n->GetPetType();const bool taoPet=type!=3&&(type>=1&&type<=13)&&n->IsPet();const bool soul=cls==clsSorcerer&&n->IsSummoned()&&n->GetNpcData()&&n->GetNpcData()->nTemplateID>=2486&&n->GetNpcData()->nTemplateID<=2489;
  if(((cls==clsTaoist&&taoPet)||soul)&&Value(r,1)&&Gate(r,soul?63600:63400,1000,c->GetObjID()))flat+=INT64(Value(r,1))*(Player(t)?50:100)/100;
 }
 // This is after Dragon::Outgoing and before all defender reductions. In
 // particular Frost Palm's flat increment never receives a dragon multiplier.
 b->SetEffectValue(Clamp(INT64(b->GetEffectValue())+flat));
}
void Incoming(CBullet* b){if(!b||b->GetBulletType()!=betDamage||b->GetEffectValue()<=0)return;auto* t=b->GetTarget();auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Player(t)?static_cast<CRole*>(t):nullptr;if(!r)return;int reduce=0;
 if(auto* a=OwnBuff(r,63630))reduce+=a->reduction;
 if(c&&r->GetClass()==clsSorcerer&&Aura(c,{32100,32101,32102,32103},r->GetObjID()))reduce+=Value(r,6);
 b->SetEffectValue(Clamp(INT64(b->GetEffectValue())*(10000-std::clamp(reduce,0,10000))/10000));
}
void AfterHit(CBullet* b,int damage){if(!b||b->GetBulletType()!=betDamage)return;auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* t=b->GetTarget();if(!t)return;
 auto* victim=Player(t)?static_cast<CRole*>(t):nullptr;
 if(victim&&b->GetEffectFlag().CheckFlag(sfbDodge)&&victim->GetClass()==clsSpear&&Value(victim,5)&&Gate(victim,63540,60000))SetBuff(victim,victim,63540,5,Value(victim,5),{{catAccurate,10,false}});
 if(damage<=0||b->GetEffectFlag().CheckFlag(sfbDodge)||b->GetEffectFlag().CheckFlag(sfbMiss)||b->GetEffectFlag().CheckFlag(sfbImmune))return;
 if(victim&&!victim->IsDead()){
  auto shield=shieldHits.find(b);const bool shielded=shield!=shieldHits.end()&&shield->second.ptr==victim&&Live(shield->second);
  if(victim->GetClass()==clsMage&&shielded&&Value(victim,4)&&Gate(victim,63130,10000))victim->ChangeMp((std::min)(Value(victim,4),(std::max)(0,victim->GetAttr(catMaxMp)-victim->GetMp())));
  if(victim->GetClass()==clsSpear&&Aura(victim,{12061})&&Value(victim,6)&&ReadyGate(victim,63550)&&Roll(3000)&&Gate(victim,63550,30000))SetBuff(victim,victim,63550,6,5000,{},0,0,0,Value(victim,6));
 }
 if(IsCopy(b))return;auto* r=Owner(c);if(!r||r->IsDead())return;const int cls=r->GetClass(),f=Family(b->GetSpellID());
 if(c!=r){if(c&&c->GetObjType()==otNpc&&cls==clsTaoist){const int type=static_cast<CNpc*>(c)->GetPetType();if((type==2||type==4||type==7||type==8)&&Value(r,5)&&ReadyGate(r,63440,c->GetObjID())&&Roll(2500)&&Gate(r,63440,1000,c->GetObjID()))ExtraHit(r,t,3005,Clamp(INT64(Attack(r,catTaoAtk,catMaxTaoAtk))*Value(r,5)/10000),spatTao);}return;}
 if(cls==clsWarrior){if(f==1038&&Value(r,2))SetBuff(r,r,63010,2,10000,{{catAntiPhyDef,Value(r,2),false}});if(f==1042&&Roll(Value(r,4)))ExtraHit(r,t,1042,Clamp(INT64(ClassAttack(r))*7000/10000+30),spatPhy);}
 if(cls==clsMage){if(f==2539&&Roll(Value(r,1)))ExtraHit(r,t,2539,Clamp(INT64(ClassAttack(r))*5000/10000+20),spatMag);
  if(f==2533&&Value(r,5)&&ReadyGate(r,63140)&&Roll(Value(r,5))&&Gate(r,63140,5000))for(auto* enemy:Area(r,t,2533,Policy("LightningAreaRadiusGrids"))){SetBuff(r,enemy,63140,5,5000,{},0,0,0,0,-1000);ExtraHit(r,enemy,2533,Clamp(INT64(ClassAttack(r))*4000/10000+25),spatMag);}}
 if(cls==clsRogue&&f==1539&&Roll(Value(r,2))&&Enemy(r,t)&&SetBuff(r,t,63210,2,6000)){auto i=buffs.find({r->GetObjID(),63210,t->GetObjID()});if(i!=buffs.end())dots[{r->GetObjID(),t->GetObjID()}]={Bound(r),Bound(t),r->GetScene(),2,1539,2500,25,Frame()+Ms(2000),3,i->second.proxy};}
 if(cls==clsArcher){if(f==2043&&Roll(Value(r,1)))ExtraHit(r,t,2041,ClassAttack(r),spatArchery,betDamage,Player(t)?5000:10000);if(f==2048&&Roll(Value(r,2)))Cooldown(r,2048,5000);if(f==2056&&Value(r,5)&&ReadyGate(r,63340)&&Roll(Value(r,5))&&Gate(r,63340,15000))Cooldown(r,2056,0,true);}
 if(cls==clsTaoist&&f!=3000&&Roll(Value(r,3)))SetBuff(r,r,63420,3,10000);
 if(cls==clsSpear){if(f==1214&&Value(r,4))ExtendArmy(r);if(Aura(r,{12060})&&Value(r,6)&&ReadyGate(r,63550)&&Roll(1500)&&Gate(r,63550,30000))SetBuff(r,r,63550,6,5000,{},0,0,Value(r,6));}
 if(cls==clsSorcerer){if(f==3208&&Roll(Value(r,3)))for(auto* enemy:Area(r,t,3208,Policy("MindCurseAreaRadiusGrids")))ExtraHit(r,enemy,3208,Clamp(INT64(ClassAttack(r))*5000/10000+10),spatMag);if(f==3209&&Roll(Value(r,5)))ExtraHit(r,r,3002,Clamp(INT64(ClassAttack(r))*3000/10000+30),spatMag,betHeal);}
}
void Healing(CBullet* b){if(!b||IsCopy(b)||b->GetBulletType()!=betHeal)return;auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Player(c)?static_cast<CRole*>(c):nullptr;auto* t=b->GetTarget();if(!r||!t||r->GetClass()!=clsTaoist||Family(b->GetSpellID())!=3002||b->GetEffectValue()<=0||t->GetHp()>=t->GetAttr(catMaxHp)||!Roll(Value(r,4)))return;
 auto& gate=healEnjoyed[t->GetObjID()];if(Live(gate.first)&&Frame()<gate.second)return;gate={Bound(t),Frame()+Ms(1000)};ExtraHit(r,t,3002,100,spatTao,betHeal);}
int HotHealing(CAuraInstance* a,CCharacter* c,CCharacter* t,int healing){auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(!a||!r||!t||r->GetClass()!=clsTaoist||healing<=0||Family(a->GetSpellID()?a->GetSpellID():a->GetID())!=3002||t->GetHp()>=t->GetAttr(catMaxHp)||!Roll(Value(r,4)))return healing;auto& gate=healEnjoyed[t->GetObjID()];if(Live(gate.first)&&Frame()<gate.second)return healing;gate={Bound(t),Frame()+Ms(1000)};ExtraHit(r,t,3002,100,spatTao,betHeal);return healing;}
int DotDamage(CAuraInstance*,CCharacter* c,CCharacter* t,int damage){auto* r=Player(t)?static_cast<CRole*>(t):nullptr;if(!r||damage<=0)return damage;int reduce=0;if(auto* a=OwnBuff(r,63630))reduce+=a->reduction;if(c&&r->GetClass()==clsSorcerer&&Aura(c,{32100,32101,32102,32103},r->GetObjID()))reduce+=Value(r,6);return Clamp(INT64(damage)*(10000-std::clamp(reduce,0,10000))/10000);}
void DotApplied(CAuraInstance* a,CCharacter* c,CCharacter* t,int damage){if(!a||damage<=0||!t)return;auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(r&&!r->IsDead()&&r->GetClass()==clsTaoist&&a->GetSpellID()>0&&Roll(Value(r,3)))SetBuff(r,r,63420,3,10000);auto* victim=Player(t)?static_cast<CRole*>(t):nullptr;if(victim&&!victim->IsDead()&&victim->GetClass()==clsMage&&Aura(victim,{25350,25351,25352,25353,25354,25355,25356})&&Value(victim,4)&&Gate(victim,63130,10000))victim->ChangeMp((std::min)(Value(victim,4),(std::max)(0,victim->GetAttr(catMaxMp)-victim->GetMp())));}
void AuraApplied(CAuraInstance* a,CCharacter* c,CCharacter* t){if(!a||!c||c!=t||!Player(c))return;auto* r=static_cast<CRole*>(c);if(a->GetID()>=12140&&a->GetID()<=12143){auto& s=armies[r->GetObjID()];const int prior=s.extended;const bool continuation=s.owner.ptr==r&&s.id==a->GetID()&&Frame()-s.captured<=2;s={Bound(r),a,a->GetID(),a->GetSpellID(),a->GetSpellLevel(),int(a->GetRemainFrm()),Frame(),a->GetStackCount(),continuation?prior:0,*a->GetExtraParam()};}}
void ResetAura(CAuraInstance* a){auto link=proxyLinks.find(a);if(link==proxyLinks.end())return;const auto key=link->second;proxyLinks.erase(link);auto b=buffs.find(key);if(b!=buffs.end()&&b->second.proxy==a){const auto old=b->second;buffs.erase(b);Undo(old);if(old.semantic==63210)dots.erase({old.source.id,old.target.id});}}
void AuraTimeup(CAuraInstance* a,CCharacter* t){if(!a||!t||a->GetID()!=15393)return;auto link=proxyLinks.find(a);if(link==proxyLinks.end())return;auto d=dots.find({std::get<0>(link->second),t->GetObjID()});if(d==dots.end()||d->second.proxy!=a||d->second.remaining<=0||Frame()<d->second.next)return;auto b=buffs.find(link->second);if(b==buffs.end()||!ValidBuff(b->second))return;const auto saved=d->second;d->second.next+=Ms(2000);--d->second.remaining;auto* r=static_cast<CRole*>(saved.owner.ptr);if(Enemy(r,t))ExtraHit(r,t,saved.source,Clamp(INT64(ClassAttack(r))*saved.rate/10000+saved.flat),spatStab);}
void AuraRemoved(CAuraInstance* a,CCharacter* t){ResetAura(a);auto* r=Player(t)?static_cast<CRole*>(t):nullptr;if(!r||!a||r->IsDead()||r->IsLoading())return;if(r->GetClass()==clsRogue&&Family(a->GetSpellID())==1532&&a->GetRemainFrm()>0&&Roll(Value(r,1)))SetBuff(r,r,63200,1,6000,{{catAccurate,4,false}});}
void ArmyConsumed(CCharacter* c,CAuraInstance* a,int count){if(!Player(c)||!a||count<=0||a->GetID()<12140||a->GetID()>12143)return;auto* r=static_cast<CRole*>(c);if(r->GetClass()!=clsSpear||!Value(r,4))return;auto& s=armies[r->GetObjID()];const int prior=s.aura==a?s.extended:0;s={Bound(r),a,a->GetID(),a->GetSpellID(),a->GetSpellLevel(),int(a->GetRemainFrm()),Frame(),a->GetStackCount(),prior,*a->GetExtraParam()};}
void NpcDied(CNpc* n,int cause){if(!n)return;healEnjoyed.erase(n->GetObjID());if(cause==cdrSuicide||!n->IsDead()||n->GetHp()>0||!n->GetNpcData()||!n->IsSummoned())return;const int id=n->GetNpcData()->nTemplateID;if(id<2491||id>2494)return;auto* r=Owner(n);if(!r||r->GetClass()!=clsRogue||r->IsDead()||r->GetScene()!=n->GetScene()||!Value(r,4))return;const int rate=Clamp(INT64(Value(r,4))*Policy("ShadowDeathHealMaxHpRateScale")/10000);ExtraHit(r,r,3002,Clamp(INT64(r->GetAttr(catMaxHp))*rate/10000),spatMag,betHeal);}
bool PreserveCrystal(CCharacter* c,CAuraInstance* a,int count){auto* r=Player(c)?static_cast<CRole*>(c):nullptr;if(!r||!a||count<=0||r->GetClass()!=clsSorcerer||a->GetID()<32041||a->GetID()>32044||!Value(r,2))return false;auto* s=r->GetPendingSpell();if(!s||Family(s->GetID())!=3207||CopySpell(c,s))return false;auto& state=Get(r);
 if(state.crystalSpell!=s->GetID()||state.crystalSerial!=s->GetSpellSerial()||state.crystalCast!=s->GetCastSerial()){state.crystalSpell=s->GetID();state.crystalSerial=s->GetSpellSerial();state.crystalCast=s->GetCastSerial();state.preserve=Roll(Value(r,2));}return state.preserve;}
int HolyComponent(CCharacter* c,CCharacter* t,int base){auto* r=Player(c)?static_cast<CRole*>(c):nullptr;INT64 extra=0;if(r)for(int id:{63450,63550})if(auto* b=OwnBuff(r,id))extra+=b->holy;int value=Clamp(INT64(base)+(extra>0?g_Random((std::min)(extra+1,INT64(2147483647))):0));value=cqyh::mount::HolyComponent(c,t,value);int defense=0;if(Player(t))if(auto* b=OwnBuff(static_cast<CRole*>(t),63550))defense=b->holyDefense;return (std::max)(0,value-defense);}
int ResistancePoints(CRole* r,bool){return r&&r->GetClass()==clsArcher&&Aura(r,{20520,20521,20522})?Value(r,4):0;}
int ResistanceRate(CCharacter* c,bool physical){if(!c||physical)return 0;auto links=magicLinks.find(c->GetObjID());if(links==magicLinks.end())return 0;int rate=0;for(const auto& key:links->second){auto i=buffs.find(key);if(i!=buffs.end()&&i->second.target.ptr==c&&ValidBuff(i->second))rate=(std::min)(rate,i->second.magResistRate);}return rate;}
int ArmorPenetration(CBullet* b){if(!b||IsCopy(b))return 0;auto* c=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Player(c)?static_cast<CRole*>(c):nullptr;return r&&r->GetClass()==clsArcher&&Family(b->GetSpellID())==2041?Value(r,6):0;}
}
