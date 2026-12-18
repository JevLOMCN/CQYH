#include "stdafx.h"
#include "ws_dragon_effects.h"
#include "excellent_effects.h"
#include "equipment_extra.h"
#include "ws_dragon_smoke.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "scene.h"
#include "spell_bullet.h"
#include "spell_instance.h"
#include "spell_config.h"
#include "spell_set.h"
#include "game_world.h"
#include "message_handler.h"
#include <algorithm>
#include <map>
#include <set>
#include <fstream>
#include <sstream>
#include <tuple>
#include <cstring>

namespace cqyh { namespace dragon {
namespace {
struct EffectSpec {
    int id,semantic,family,target,legacyProcTag,flags,cdSpell,cdGroup;
    std::vector<int> auras,maps,bound;
};
#include "ws_dragon_effect_specs.generated.h"
const EffectSpec* Spec(int id){id%=100000;const auto* end=Specs+sizeof(Specs)/sizeof(Specs[0]);const auto* row=std::lower_bound(Specs,end,id,[](const EffectSpec& s,int value){return s.id<value;});return row!=end&&row->id==id?row:nullptr;}
int Semantic(int id){const auto* s=Spec(id);return s?s->semantic:0;}
enum class ProcKind {None,Aura,AttackSpeed,Damage,GreenPoison};
struct ProcAction {int semantic;ProcKind kind;int source,visual,ticks,delay;};
const ProcAction* Action(int id){
    // Legacy tags in Specs are not native aura IDs. Every action below is
    // explicitly typed and joins an actual native template or native event.
    static const ProcAction actions[]={
        {1005,ProcKind::AttackSpeed,0,0,0,5000},
        {1006,ProcKind::Damage,1030,1030,3,1000},
        {1008,ProcKind::Damage,1030,1030,1,1000},
        {1011,ProcKind::Damage,2533,2533,1,1000},
        {1024,ProcKind::GreenPoison,30040,0,0,0},
        {1042,ProcKind::Damage,1536,1536,1,2500},
        {1090,ProcKind::Aura,20423,0,0,0},
        {1095,ProcKind::Damage,2041,2041,3,1000},
        {1124,ProcKind::Damage,1200,1200,3,1000}};
    for(const auto& a:actions)if(a.semantic==id)return &a;return nullptr;
}
const std::vector<const EffectSpec*>& AuraProcs(){static const auto rows=[](){std::vector<const EffectSpec*> out;for(const auto& s:Specs)if(const auto* a=Action(s.semantic))if(a->kind!=ProcKind::GreenPoison)out.push_back(&s);return out;}();return rows;}
bool Contains(const std::vector<int>& ids,int id){return std::find(ids.begin(),ids.end(),id)!=ids.end();}
int Sum(const ActiveEffects& effects,int semantic){INT64 n=0;for(const auto& e:effects)if(Semantic(e.id)==semantic)n+=e.value;return int(std::clamp<INT64>(n,-2147483647,2147483647));}
int Now(){return CGameWorld::GetInstance().GetGameFrame();}
CRole* Owner(CCharacter* c){if(!c)return nullptr;if(c->GetObjType()==otRole)return static_cast<CRole*>(c);return c->GetHostID()?CGameWorld::GetInstance().FindRole(c->GetHostID()):nullptr;}
bool Wild(CCharacter* c){return c&&c->GetObjType()==otNpc&&!c->GetHostID();}
bool Player(CCharacter* c){return c&&c->GetObjType()==otRole;}
bool Pet(CCharacter* c){return c&&c->GetHostID()&&c->GetObjType()==otNpc;}
bool Target(int flags,CCharacter* c){if(!flags)return true;return (flags&0x8000&&Player(c))||(flags&0x20&&Wild(c))||(flags&0x1000&&Pet(c))||(flags&0x10&&Wild(c)&&static_cast<CNpc*>(c)->GetNpcData()->nQuality<6);}
bool Roll(int chance){return chance>0&&g_Random(RATE_MAX)<std::clamp(chance,0,int(RATE_MAX));}
bool Evidence(CRole* r){return r&&std::strncmp(r->GetUserName(),"wsflow_",7)==0;}
bool Proc(CRole* r,int effect,int chance,CBullet* b=nullptr){if(chance<=0)return false;const int roll=g_Random(RATE_MAX);const bool passed=roll<std::clamp(chance,0,int(RATE_MAX));if(Evidence(r))INF("WS dragon rng owner=%u effect=%d chance=%d roll=%d passed=%d spell=%d serial=%d target=%u",r->GetObjID(),effect,chance,roll,int(passed),b?b->GetSpellID():0,b?b->GetSpellSerial():0,b&&b->GetTarget()?b->GetTarget()->GetObjID():0);return passed;}
int Scale(int value,int rate){return int(std::clamp<INT64>(INT64(value)*(10000LL+rate)/10000LL,0,2147483647));}
int Magnitude(int n){return n<0?-n:n;}
// The source reference links old main actions1430.. and1600.. to their
// public skills. Hidden children inherit only that skill's effect family.
int Family(int id){
    while(id>=10000)id/=10;
    switch(id){
    case 1430:return 1032;case 1431:return 1033;case 1432:return 1034;case 1433:return 1036;case 1434:return 1038;case 1435:return 1039;
    case 1930:return 1531;case 1931:return 1535;case 1932:return 1539;case 1933:return 1534;case 1934:return 1541;
    case 1600:case 1601:return 1203;case 1602:return 1208;case 1603:case 1604:return 1210;
    case 1219:return 1204;case 3217:return 3201;case 3218:return 3207;case 3028:return 3005;case 2059:return 2041;
    default:return id;
    }
}
bool SameFamily(const EffectSpec& s,int spell){return s.family&&s.family==Family(spell);}
CAuraInstance* OwnedAura(CCharacter* target,int id,UINT32 caster=0){if(!target)return nullptr;for(int type=auetNone;type<auetTotal;++type){auto* a=target->GetAuraList().BeginAura(type);while((a=target->GetAuraList().NextAura(type,a))!=nullptr)if(!a->NeedRemove()&&a->GetID()==id&&(!caster||a->GetCasterID()==caster))return a;}return nullptr;}
bool AnyAura(CCharacter* c,std::initializer_list<int> ids){for(int id:ids)if(OwnedAura(c,id))return true;return false;}
struct Timed {
    CRole* owner{};int speedUntil{},speed{},speedApplied{},flatUntil{},flat{},holyUntil{},holy{},shieldUntil{},shield{};
    int lastSerial=-1,lastCast=-1,lastSpell=0,dashFamily=0,steedUntil=0;
};
auto& timed=*new std::map<UINT32,Timed>();
Timed& State(CRole* r){auto& s=timed[r->GetObjID()];if(s.owner!=r)s=Timed{};s.owner=r;return s;}
Timed* Existing(CRole* r){auto i=timed.find(r->GetObjID());return i!=timed.end()&&i->second.owner==r?&i->second:nullptr;}
struct Mark {CCharacter* actor{};CRole* owner{};int until{},value{};};
auto& marks=*new std::map<std::pair<UINT32,UINT32>,Mark>();
struct SummonState{CNpc* actor{};CRole* owner{};UINT32 actorID{},ownerID{};int hpRate{},defRate{};};
auto& summons=*new std::map<std::pair<UINT32,UINT32>,SummonState>();
auto& bulletProcs=*new std::map<CBullet*,int>();
auto& damageSource=*new std::map<CBullet*,int>();
thread_local int copyDepth=0,copySource=0,copyVisual=0;thread_local UINT32 copyOwner=0;
bool IsCopySpell(CCharacter* actor,CSpell* spell){return copyDepth&&actor&&spell&&actor->GetObjID()==copyOwner&&spell->GetID()==copyVisual;}
int DamageSpell(CBullet* b){const auto i=damageSource.find(b);return i==damageSource.end()?b->GetSpellID():i->second;}
bool IsDamageCopy(CBullet* b){return damageSource.find(b)!=damageSource.end();}
struct Periodic {CRole* owner{};CCharacter* target{};UINT32 ownerID{},targetID{};int semantic{},source{},visual{},next{},remaining{},interval{};CAuraInstance* proxy{};int end{};};
auto& periodic=*new std::map<std::tuple<UINT32,UINT32,int>,Periodic>();
struct AttackSlow {CRole* target{};CRole* owner{};UINT32 targetID{},ownerID{};int until{};CAuraInstance* proxy{};};
auto& attackSlows=*new std::map<UINT32,AttackSlow>();
struct ProcLink {UINT32 owner{},target{};int semantic{},end{};};
auto& procLinks=*new std::map<CAuraInstance*,ProcLink>();
struct HitCooldown {CRole* owner{};int spell{},group{},milliseconds{},chance{},ready{};bool disqualified=false;};
auto& hitCooldowns=*new std::map<std::tuple<UINT32,int,int,int>,HitCooldown>();
struct AuraWeakening{CCharacter* target{};UINT32 id{};int rate{};};
auto& weakened=*new std::map<CAuraInstance*,AuraWeakening>();
bool Gate(CRole* r,int effect,int milliseconds){const auto id=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,54000+effect);if(!r->GetCoolDown().CheckReady(id))return false;INT32 n=CONVERT_TIME(milliseconds);r->AddCooldown(id,n);return true;}
const std::map<std::string,int>& Balance(){static const auto values=[](){
    std::map<std::string,int> v{{"ShieldHpRate",1000},{"ShieldDurationMs",5000},{"MindCurseDamageRate",2000},{"SoulDestructionDamageRate",3000},{"CrystalManaRecoveryRate",500},{"PhantomDamageDurationMs",5000},{"SpiritLockDurationMs",15000},{"ProcAreaGrids",1},{"BloodWildBasePerLevel",700},{"BloodWildBaseChance",1000},{"LightningExtraDelayMs",1000}};
    std::ifstream file("commonconfig/setting/ws_dragon_effect_balance.txt");std::string line,key,extra;int n=0;
    while(std::getline(file,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);if(!(row>>key>>n)||row>>extra||!v.count(key)||n<1||n>60000){WRN("WS dragon invalid reconstructed effect policy row ignored");continue;}v[key]=n;}return v;
}();return values;}
int Policy(const char* key){return Balance().at(key);}
void Shield(CRole* r,int duration){auto& s=State(r);s.shield=(std::max)(1,int(std::clamp<INT64>(INT64(r->GetAttr(catMaxHp))*Policy("ShieldHpRate")/10000,0,2147483647)));s.shieldUntil=Now()+CONVERT_TIME(duration);if(Evidence(r))INF("WS dragon shield owner=%u pool=%d duration=%d until=%d",r->GetObjID(),s.shield,duration,s.shieldUntil);}
void ReduceCooldown(CRole* r,int spell,int group,int ms,bool reset=false){
    auto change=[&](int id){if(!id)return;auto& cd=r->GetCoolDown();const int old=(std::max)(0,cd.GetRemainFrm(id));if(!old)return;const int next=reset?0:(std::max)(0,old-CONVERT_TIME(ms));if(cd.ChangeRemainFrm(id,next-old)){CCliMessageHandler::GetInstance().DoAddCooldown(r,id,next);if(Evidence(r))INF("WS dragon cooldown owner=%u key=%u before=%d after=%d reduction=%d reset=%d",r->GetObjID(),unsigned(id),old,next,ms,int(reset));}};
    std::set<int> groups;if(group)groups.insert(group);
    if(spell){change(MakeCoolDownID(COOLDOWN_SPELL,spell));
        // The effective native cooldown includes every configured shared group.
        // Derive only from the owner's actual learned/rune variant, so an
        // unlearned reset target cannot shorten another skill's shared group.
        if(auto* learned=r->GetSpellBook().GetMainSpell(spell)){const auto* data=learned->GetData();for(int i=0;i<data->m_nCdGrpCount;++i)groups.insert(data->m_CdGrp[i].m_nCdGrpID);}}
    for(int id:groups)if(id)change(MakeCoolDownID(COOLDOWN_GROUP,id));
}
int DashFamily(CRole* r){
    if(!r||r->GetMoveState()!=CMS_DASH)return 0;
    const auto i=timed.find(r->GetObjID());return i!=timed.end()&&i->second.owner==r?i->second.dashFamily:0;
}
int DashReduction(CRole* r,const ActiveEffects& effects){const int f=DashFamily(r);return f==1035?Magnitude(Sum(effects,1100)):f==1204?Magnitude(Sum(effects,1118)):0;}
void Trigger(CCharacter* caster,CCharacter* target,int id,int level,int rune=0){
    if(!caster||!target||caster->IsDead()||caster->GetScene()!=target->GetScene()||!caster->CanAttack(target))return;
    auto* skill=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(id,level,rune);if(!skill)return;
    // AfterHit runs after the primary HP change. A killed primary remains
    // the impact position, never a valid locked damage target. Native
    // positional preparation preserves range/terrain/relationship checks;
    // the normal scanner admits only the remaining live enemies.
    const bool dead=target->IsDead();const UINT32 primary=target->GetObjID();const INT64 x=target->GetX(),y=target->GetY(),z=target->GetZ();int result=0;
    if(id==25494||id==20500||dead){
        CSpellCopy copy;skill->CopyTo(&copy);
        if(id==25494||id==20500)copy.SetAttr(satOnCast,103);
        if(id==20500){if(auto* damage=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(20501,level,0)){*copy.GetExParam()=*damage->GetExParam();copy.SetAttr(satBeforeEffect,damage->GetAttr(satBeforeEffect));}
            copy.SetAttr(satRangeParam1,9);copy.SetAttr(satRangeParam2,3);}
        if(dead){copy.SetAttr(satLockType,spltPos);copy.SetAttr(satTargetDeadLimit,0);}
        result=caster->CastInstantSpell(caster,&copy,dead?nullptr:target,x,y,z);
    }else result=caster->CastInstantSpell(caster,skill,target,x,y,z);
    auto* owner=Owner(caster);if(Evidence(owner))INF("WS dragon area owner=%u actor=%u primary=%u child=%d dead=%d x=%lld y=%lld result=%d",owner->GetObjID(),caster->GetObjID(),primary,id,int(dead),x,y,result);
}
CAuraInstance* NativeStatus(CCharacter* caster,CCharacter* target,CBullet* b,int id){
    auto* data=CSpellConfig::GetInstance().FindAuraTemplate(id);if(!data){CRI("WS dragon native aura action template missing id=%d",id);return nullptr;}if(!caster||!target)return nullptr;
    auto* a=target->AppendAura(data,caster,caster->GetObjID(),b?b->GetSpellExParam():nullptr,0,1,b?b->GetSpellID():0,b?b->GetSpellLevel():0);
    auto* r=Owner(caster);if(Evidence(r))INF("WS dragon append owner=%u target=%u aura=%d applied=%d",r->GetObjID(),target->GetObjID(),id,int(a!=nullptr));return a;
}
bool Append(CCharacter* caster,CCharacter* target,CBullet* b,int id){return NativeStatus(caster,target,b,id)!=nullptr;}

void RemoveSlow(std::map<UINT32,AttackSlow>::iterator i){
    auto old=i->second;attackSlows.erase(i);if(CGameWorld::GetInstance().FindRole(old.targetID)!=old.target)return;
    const int before=old.target->GetAttr(catAtkSpeed);old.target->GetAttrList().AddAttrA(old.target,catAtkSpeed,1);
    if(CGameWorld::GetInstance().FindRole(old.ownerID)==old.owner&&Evidence(old.owner))INF("WS dragon attackslow owner=%u target=%u delta=1 before=%d after=%d until=%d now=%d",old.ownerID,old.targetID,before,old.target->GetAttr(catAtkSpeed),old.until,Now());
}
void ApplySlow(CRole* r,CCharacter* target,CAuraInstance* proxy){
    if(!r||!Player(target)||target->IsDead())return;auto* victim=static_cast<CRole*>(target);auto i=attackSlows.find(target->GetObjID());
    if(i!=attackSlows.end()&&i->second.target!=victim){attackSlows.erase(i);i=attackSlows.end();}
    const int before=target->GetAttr(catAtkSpeed);const bool fresh=i==attackSlows.end();if(fresh)target->GetAttrList().AddAttrA(target,catAtkSpeed,-1);
    auto& state=attackSlows[target->GetObjID()];state={victim,r,victim->GetObjID(),r->GetObjID(),Now()+int(proxy->GetRemainFrm()),proxy};procLinks[proxy]={r->GetObjID(),target->GetObjID(),1005,state.until};
    if(Evidence(r))INF("WS dragon attackslow owner=%u target=%u delta=%d before=%d after=%d until=%d now=%d",r->GetObjID(),target->GetObjID(),fresh?-1:0,before,target->GetAttr(catAtkSpeed),state.until,Now());
}
bool ApplyProcAction(CRole* r,CCharacter* target,CBullet* b,const EffectSpec& s){
    const auto* action=Action(s.semantic);if(!action){CRI("WS dragon missing typed proc action effect=%d",s.semantic);return false;}
    if(action->kind==ProcKind::Aura)return Append(r,target,b,action->source);
    if(action->kind==ProcKind::AttackSpeed){auto* proxy=NativeStatus(r,target,b,10300);if(!proxy)return false;ApplySlow(r,target,proxy);return true;}
    if(action->kind!=ProcKind::Damage||!target||target->IsDead())return false;
    CAuraInstance* proxy=nullptr;if(s.semantic!=1011){proxy=NativeStatus(r,target,b,s.legacyProcTag);if(!proxy)return false;}
    const int delay=s.semantic==1011?Policy("LightningExtraDelayMs"):action->delay;
    periodic[{r->GetObjID(),target->GetObjID(),s.semantic}]={r,target,r->GetObjID(),target->GetObjID(),s.semantic,action->source,action->visual,Now()+CONVERT_TIME(delay),action->ticks,CONVERT_TIME(action->delay)};
    auto& queued=periodic[{r->GetObjID(),target->GetObjID(),s.semantic}];queued.proxy=proxy;queued.end=proxy?Now()+int(proxy->GetRemainFrm()):Now()+CONVERT_TIME(delay);
    if(proxy)procLinks[proxy]={r->GetObjID(),target->GetObjID(),s.semantic,queued.end};
    if(Evidence(r))INF("WS dragon periodic owner=%u target=%u effect=%d source=%d visual=%d count=%d interval=%d next=%d",r->GetObjID(),target->GetObjID(),s.semantic,action->source,action->visual,action->ticks,action->delay,Now()+CONVERT_TIME(delay));return true;
}
void DetachProc(CAuraInstance* aura){
    auto link=procLinks.find(aura);if(link==procLinks.end())return;const auto saved=link->second;procLinks.erase(link);
    if(saved.semantic==1005){auto slow=attackSlows.find(saved.target);if(slow!=attackSlows.end()&&slow->second.proxy==aura)RemoveSlow(slow);return;}
    auto damage=periodic.find({saved.owner,saved.target,saved.semantic});if(damage!=periodic.end()&&damage->second.proxy==aura){
        // A natural expiry at the last pulse frame must not race away the
        // third real hit. An early dispel/removal cancels future pulses.
        if(Now()<saved.end)periodic.erase(damage);else damage->second.proxy=nullptr;
    }
}
void DamageCopy(Periodic p){
    if(!p.owner||!p.target||CGameWorld::GetInstance().FindRole(p.ownerID)!=p.owner||CGameWorld::GetInstance().FindValidCharacter(p.targetID)!=p.target||p.target->IsDead()||p.owner->GetScene()!=p.target->GetScene()||!p.owner->CanAttack(p.target))return;
    CSpell* skill=p.owner->GetSpellBook().GetMainSpell(p.source);if(!skill)skill=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(p.source,0,0);
    if(!skill){CRI("WS dragon native damage action template missing id=%d",p.source);return;}
    CSpellCopy copy;skill->CopyTo(&copy);copy.SetIDLevelRune(p.visual,skill->GetLevel(),0);
    copy.SetAttr(satCastType,spctSubSpell);copy.SetAttr(satOnCast,101);std::memset(copy.GetData()->m_ExCastPoint,0,sizeof(copy.GetData()->m_ExCastPoint));
    copy.SetAttr(satBeforeEffect,skill->GetAttr(satBeforeEffect));copy.SetAttr(satAfterEffect,0);copy.SetAttr(satTrigEvent,0);copy.SetAttr(satLockType,spltObject);
    copy.SetAttr(satInitialCostValue,0);copy.SetAttr(satInitialCostValuePct,0);copy.SetAttr(satDurativeCostValue,0);copy.SetAttr(satDurativeCostValuePct,0);copy.SetAttr(satModifierCostValue,0);copy.SetAttr(satModifierCostValuePct,0);copy.SetAttr(satItemCostID,0);copy.SetAttr(satItemCostCount,0);copy.SetAttr(satDuraCost,0);copy.SetAttr(satSelfCoolDown,0);copy.SetAttr(satCoolDownTriggerType,spcdtOnPrepare);copy.GetData()->m_nCdGrpCount=0;
    copy.SetAttr(satPrepareTimeMin,0);copy.SetAttr(satPrepareTimeMax,0);copy.SetAttr(satHardTime,0);copy.SetAttr(satMaxGrids,1000);copy.SetAttr(satIgnoreObstacle,1);
    struct Scope {int depth,source,visual;UINT32 owner;Scope(const Periodic& p):depth(copyDepth),source(copySource),visual(copyVisual),owner(copyOwner){++copyDepth;copySource=p.source;copyVisual=p.visual;copyOwner=p.ownerID;}~Scope(){copyDepth=depth;copySource=source;copyVisual=visual;copyOwner=owner;}} scope(p);
    // An already-applied periodic effect is not another manual cast. Use
    // the real spell-instance/bullet kernel without MP/CD/hard-time or a
    // new caster-alive/control/range gate. Native target checks, rolls,
    // defenses, immunity, HP application and WS97 remain authoritative.
    CSpellInstance instance;int result=instance.Init(&copy,p.owner,p.ownerID,Now(),p.owner->GetX(),p.owner->GetY(),p.owner->GetZ());
    if(result==errSuccess){if(!instance.GetScanner().Init(p.owner,&copy,p.owner->GetFaceDirection()))result=errSpellUnknown;else{
        instance.GetScanner().SetCenterPt(p.owner->GetX(),p.owner->GetY(),p.owner->GetZ());instance.GetScanner().SetTargetPt(p.target->GetX(),p.target->GetY(),p.target->GetZ());
        result=p.owner->CheckTarget(&instance,p.target);if(result==errSuccess){instance.GetScanner().LockTarget(p.target);result=instance.DoEffect(p.owner);}
    }}
    if(Evidence(p.owner))INF("WS dragon repeathit owner=%u target=%u effect=%d source=%d visual=%d result=%d remaining=%d",p.ownerID,p.targetID,p.semantic,p.source,p.visual,result,p.remaining);
}
void PeriodicTick(CRole* r){
    auto slow=attackSlows.find(r->GetObjID());if(slow!=attackSlows.end()){if(slow->second.target!=r)attackSlows.erase(slow);else if(r->IsDead()||Now()>=slow->second.until)RemoveSlow(slow);}
    std::vector<Periodic> due;
    for(auto i=periodic.lower_bound({r->GetObjID(),0,0});i!=periodic.end()&&std::get<0>(i->first)==r->GetObjID();){auto p=i->second;
        if(p.owner!=r||CGameWorld::GetInstance().FindValidCharacter(p.targetID)!=p.target||p.target->IsDead()){i=periodic.erase(i);continue;}
        if(Now()<p.next){++i;continue;}--i->second.remaining;i->second.next+=i->second.interval;const bool finished=i->second.remaining<=0;
        if(finished)i=periodic.erase(i);else ++i;due.push_back(p);
    }
    // Native damage may remove auras/dead targets and cancel another entry.
    // Do not retain a map iterator across that reentrant native application.
    for(auto& p:due){if(p.proxy){const auto link=procLinks.find(p.proxy);if(link==procLinks.end()&&Now()<p.end)continue;}DamageCopy(p);}
}
bool DamageSemantic(int id){switch(id){case 1001:case 1002:case 1003:case 1004:case 1009:case 1010:case 1012:case 1013:case 1014:case 1015:case 1017:case 1018:case 1020:case 1021:case 1025:case 1033:case 1035:case 1041:case 1089:case 1093:case 1094:case 1098:case 1104:case 1116:case 1117:case 1143:case 1144:case 1145:case 1149:case 1151:return true;default:return false;}}
bool Normal(CBullet* b){switch(DamageSpell(b)){case 1030:case 1200:case 1530:case 2041:case 2059:case 3000:case 3200:return true;default:return false;}}
bool Slowed(CCharacter* c){return c&&(c->GetAttrList().GetAttrB(catWalkSpeed)>0||c->GetAttrList().GetAttrB(catRunSpeed)>0);}
void RefreshSummon(SummonState& s){if(!s.actor||!s.owner||CGameWorld::GetInstance().FindNpc(s.actorID)!=s.actor||CGameWorld::GetInstance().FindRole(s.ownerID)!=s.owner)return;
    const auto& effects=ActiveFor(s.owner);const int hpBefore=s.actor->GetAttr(catMaxHp),defBefore=s.actor->GetAttr(catMaxPhyDef),oldHpRate=s.hpRate,oldDefRate=s.defRate;const int value=Sum(effects,1026);const int next=s.actor->GetPetType()==2||s.actor->GetPetType()==4?value:0;
    if(next!=s.hpRate){s.actor->GetAttrList().AddAttrB(s.actor,catMaxHp,next-s.hpRate);s.hpRate=next;}
    if(next!=s.defRate){for(int attr:{catPhyDef,catMaxPhyDef,catMagDef,catMaxMagDef})s.actor->GetAttrList().AddAttrB(s.actor,attr,next-s.defRate);s.defRate=next;}
    if(Evidence(s.owner)&&(oldHpRate!=s.hpRate||oldDefRate!=s.defRate))INF("WS dragon summonattr owner=%u actor=%u type=%d oldhprate=%d hprate=%d olddefrate=%d defrate=%d hpbefore=%d hpafter=%d defbefore=%d defafter=%d",s.ownerID,s.actorID,s.actor->GetPetType(),oldHpRate,s.hpRate,oldDefRate,s.defRate,hpBefore,s.actor->GetAttr(catMaxHp),defBefore,s.actor->GetAttr(catMaxPhyDef));
}
}
void DashStarted(CCharacter* actor){
    if(!actor||actor->GetObjType()!=otRole)return;auto* r=static_cast<CRole*>(actor);auto* spell=actor->GetPendingSpell();if(!spell)spell=actor->GetCastingSpell();
    const int family=spell?Family(spell->GetID()):0;auto& s=State(r);s.dashFamily=family==1035||family==1204?family:0;
    if(Evidence(r))INF("WS dragon dash owner=%u spell=%d family=%d state=%d",r->GetObjID(),spell?spell->GetID():0,s.dashFamily,r->GetMoveState());
}
void Attributes(const ActiveEffects& effects,int cls,std::array<int,128>& attrs){
    for(const auto& e:effects)switch(Semantic(e.id)){
    case 1044:attrs[catMaxHp]+=e.value;break;case 1045:attrs[catMaxMp]+=e.value;break;
    case 1046:for(int a:{catMaxPhyAtk,catMaxStabAtk,catMaxArcheryAtk})attrs[a]+=e.value;break;
    case 1047:for(int a:{catMaxMagAtk,catMaxTaoAtk})attrs[a]+=e.value;break;default:break;}
}
int MagicHitBonus(CCharacter* owner){auto* r=Owner(owner);const int bonus=r?Sum(ActiveFor(r),1132):0;if(Evidence(r))INF("WS dragon magichit owner=%u actor=%u bonus=%d",r->GetObjID(),owner->GetObjID(),bonus);return bonus;}
int EquipmentRequirement(CRole* role,int required){const int reduction=role?std::clamp(Magnitude(Sum(ActiveFor(role),1049)),0,10000):0;const int after=role?Scale(required,-reduction):required;if(Evidence(role))INF("WS dragon requirement owner=%u before=%d reduction=%d after=%d",role->GetObjID(),required,reduction,after);return after;}
int CharmDuration(CCharacter* owner,int duration){auto* r=Owner(owner);const int bonus=r?(std::max)(0,Sum(ActiveFor(r),1101)):0;const int after=r?int((std::min)(INT64(2147483647),INT64(duration)+bonus)):duration;if(Evidence(r))INF("WS dragon charmduration owner=%u actor=%u before=%d bonus=%d after=%d",r->GetObjID(),owner->GetObjID(),duration,bonus,after);return after;}
int TriggerBonus(CCharacter* owner,int spellID,int auraID){
    auto* r=Owner(owner);if(!r)return 0;int bonus=0;
    for(const auto& e:ActiveFor(r)){const auto* s=Spec(e.id);if(!s||s->semantic==1031||s->semantic==1091)continue;
        if((s->flags&2)&&auraID&&Contains(s->auras,auraID))bonus+=e.value;
        else if((s->flags&4)&&Contains(s->bound,spellID))bonus+=e.value;
    }return std::clamp(bonus,0,10000);
}
namespace {
CRole* RegisteredPet(CCharacter* actor,int type){
    if(!Pet(actor)||actor->IsDead())return nullptr;auto* pet=static_cast<CNpc*>(actor);auto* r=Owner(actor);
    if(pet->GetPetType()!=type||!pet->IsPet()||!r||r->IsDead()||r->IsLoading()||r->GetScene()!=pet->GetScene())return nullptr;
    for(int i=0;i<r->GetPetCount();++i)if(r->GetPetNpcID(i)==pet->GetObjID())return r;return nullptr;
}
bool WildEnemy(CCharacter* actor,CCharacter* target){return actor&&Wild(target)&&!target->IsDead()&&actor->GetScene()==target->GetScene()&&actor->CanAttack(target);}
int NativeChance(CRole* r,CCharacter* actor,CCharacter* target,int spell,int effect,int base,int bonus,int roll,bool inclusive){
    const int chance=int(std::clamp<INT64>(INT64(base)+(std::max)(0,bonus),0,RATE_MAX));
    if(Evidence(r))INF("WS dragon nativeproc owner=%u actor=%u target=%u spell=%d effect=%d base=%d bonus=%d chance=%d roll=%d passed=%d inclusive=%d",r->GetObjID(),actor->GetObjID(),target?target->GetObjID():0,spell,effect,base,bonus,chance,roll,int(inclusive?roll<=chance:roll<chance),int(inclusive));
    return chance;
}
}
bool BulletTriggerRoll(CBullet* b,int baseChance,int roll){
    if(!b)return roll<baseChance;auto* actor=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* target=b->GetTarget();
    int bonus=TriggerBonus(actor,b->GetSpellID(),0),effect=0;CRole* r=nullptr;
    if(b->GetSpellID()==2041&&Player(actor)&&b->GetEventOwner()==actor&&WildEnemy(actor,target)){
        auto* event=actor->GetPendingEventNode();int occasion=0,source=0,registration=0;
        if(event){SplitEventKey(event->qwEventKey,occasion,source,registration);if(event->nRootSpellID==2043&&source==sesFromSpell&&registration==2043){r=static_cast<CRole*>(actor);effect=1091;bonus+=Sum(ActiveFor(r),1091);}}
    }else if(b->GetSpellID()==6049&&WildEnemy(actor,target)){
        r=RegisteredPet(actor,5);if(r){effect=1031;bonus+=Sum(ActiveFor(r),1031);}
    }
    if(effect)return roll<NativeChance(r,actor,target,b->GetSpellID(),effect,baseChance,bonus,roll,false);
    return roll<std::clamp<INT64>(INT64(baseChance)+bonus,0,RATE_MAX);
}
bool CharTriggerRoll(CCharacter* actor,int baseChance,int roll){
    const int spell=actor&&actor->GetPendingSpell()?actor->GetPendingSpell()->GetID():0;const int aura=actor&&actor->GetPendingAura()?actor->GetPendingAura()->GetID():0;
    const int bonus=TriggerBonus(actor,spell,aura);auto* r=Owner(actor);const INT64 chance=INT64(baseChance)+bonus;
    if(Evidence(r))INF("WS dragon charproc owner=%u actor=%u spell=%d aura=%d base=%d bonus=%d chance=%lld roll=%d passed=%d",r->GetObjID(),actor->GetObjID(),spell,aura,baseChance,bonus,chance,roll,int(roll<chance));
    return roll<chance;
}
bool PetTriggerRoll(CCharacter* actor,int baseChance){
    const int roll=g_Random(0,RATE_MAX);auto* r=RegisteredPet(actor,6);auto* spell=actor?actor->GetPendingSpell():nullptr;
    auto* target=spell?CGameWorld::GetInstance().FindValidCharacter(spell->GetScanner().GetLockedTarget()):nullptr;
    if(r&&spell&&spell->GetID()==6055&&WildEnemy(actor,target))return roll<=NativeChance(r,actor,target,6055,1031,baseChance,Sum(ActiveFor(r),1031),roll,true);
    return roll<=baseChance;
}
bool BloodClawMonster(CCharacter* actor,CCharacter* target){
    auto* r=RegisteredPet(actor,9);auto* spell=actor?actor->GetPendingSpell():nullptr;
    if(!r||!spell||spell->GetID()!=6056||!WildEnemy(actor,target))return false;
    const int bonus=Sum(ActiveFor(r),1031);if(bonus<=0)return false;
    // The current MDT has no wild-monster claw roll. Reuse its actual
    // 60560 -> SpellFlag1 -> BeforeEffect path, with an explicitly
    // reconstructed, separately adjustable wild base probability.
    auto* pet=static_cast<CNpc*>(actor);const int base=int(std::clamp<INT64>(INT64(Policy("BloodWildBasePerLevel"))*pet->GetPetLevel()+Policy("BloodWildBaseChance"),0,RATE_MAX));
    const int roll=g_Random(RATE_MAX);return roll<NativeChance(r,actor,target,6056,1031,base,bonus,roll,false);
}
bool BloodClawTarget(CBullet* b){
    if(!b||b->GetSpellID()!=6056||!b->GetSpellFlag().CheckFlag(1))return false;
    auto* actor=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=RegisteredPet(actor,9);
    const bool valid=r&&WildEnemy(actor,b->GetTarget())&&Sum(ActiveFor(r),1031)>0;
    if(valid&&Evidence(r))INF("WS dragon bloodclaw owner=%u actor=%u target=%u spell=%d flag=%d",r->GetObjID(),actor->GetObjID(),b->GetTarget()->GetObjID(),b->GetSpellID(),int(b->GetSpellFlag().CheckFlag(1)));
    return valid;
}
void EffectTick(CRole* r){
    cqyh::excellent::Tick(r);cqyh::equipment_extra::Tick(r);
    if(!r)return;PeriodicTick(r);SmokeTick(r);auto it=timed.find(r->GetObjID());if(it!=timed.end()&&it->second.owner==r){auto& s=it->second;const int now=Now();
        if(r->GetMoveState()!=CMS_DASH||r->IsDead())s.dashFamily=0;
        const int speed=!r->IsDead()&&now<s.speedUntil?-Magnitude(s.speed):0;
        if(speed!=s.speedApplied){r->GetAttrList().AddAttrB(r,catWalkSpeed,speed-s.speedApplied);r->GetAttrList().AddAttrB(r,catRunSpeed,speed-s.speedApplied);s.speedApplied=speed;}
        if(r->IsDead()){s.shield=s.flat=s.holy=0;s.shieldUntil=s.flatUntil=s.holyUntil=s.steedUntil=0;}
    }
    if(Now()%8==int(r->GetObjID()%8))for(auto i=summons.lower_bound({r->GetObjID(),0});i!=summons.end()&&i->first.first==r->GetObjID();){auto& s=i->second;if(!s.actor||CGameWorld::GetInstance().FindNpc(i->first.second)!=s.actor||s.owner!=r||s.actor->GetHostID()!=r->GetObjID()){i=summons.erase(i);continue;}RefreshSummon(s);++i;}
    for(auto i=hitCooldowns.lower_bound({r->GetObjID(),0,0,0});i!=hitCooldowns.end()&&std::get<0>(i->first)==r->GetObjID();){auto& h=i->second;if(h.owner!=r){i=hitCooldowns.erase(i);continue;}if(Now()<h.ready){++i;continue;}if(!h.disqualified&&!r->IsDead()&&(!h.chance||Proc(r,1103,h.chance)))ReduceCooldown(r,h.spell,h.group,h.milliseconds);i=hitCooldowns.erase(i);}
}
void ForgetEffects(CRole* r){cqyh::excellent::Forget(r);cqyh::equipment_extra::Forget(r);if(!r)return;SmokeForget(r);timed.erase(r->GetObjID());for(auto i=attackSlows.begin();i!=attackSlows.end();)if(i->second.owner==r||i->second.target==r){auto old=i++;RemoveSlow(old);}else ++i;for(auto i=periodic.lower_bound({r->GetObjID(),0,0});i!=periodic.end()&&std::get<0>(i->first)==r->GetObjID();)i=periodic.erase(i);for(auto i=marks.begin();i!=marks.end();)if(i->second.owner==r)i=marks.erase(i);else ++i;for(auto i=summons.begin();i!=summons.end();)if(i->second.owner==r)i=summons.erase(i);else ++i;for(auto i=hitCooldowns.begin();i!=hitCooldowns.end();)if(i->second.owner==r)i=hitCooldowns.erase(i);else ++i;}
void Outgoing(CBullet* b){
    if(!b||cqyh::excellent::IsCopy(b)||b->GetBulletType()!=betDamage||b->GetEffectValue()<=0)return;
    auto* caster=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Owner(caster);auto* target=b->GetTarget();if(!r||!target)return;
    const auto& effects=ActiveFor(r);const int spell=DamageSpell(b),family=Family(spell);int rate=0,flat=0;
    // Ordinary player skill entries affect the actual role; pets inherit only
    // specifically described summon effects, rather than the master's spells.
    if(caster==r)for(const auto& e:effects){const auto* s=Spec(e.id);if(!s)continue;
        if(DamageSemantic(s->semantic)&&SameFamily(*s,spell)&&Target(s->target,target))rate+=e.value;
        if(!s->maps.empty()&&Wild(target)&&target->GetScene()&&Contains(s->maps,target->GetScene()->GetSceneTempID()))rate+=e.value;
    }
    if(caster==r&&Normal(b)&&Wild(target))rate+=Sum(effects,1051);
    if(Pet(target)&&caster==r)rate+=Magnitude(Sum(effects,2032));
    if(caster!=r){
        if(Player(target)){rate+=Sum(effects,1048);flat+=int(INT64(r->GetAttr(catMaxTaoAtk))*Sum(effects,1023)/10000);}
        if(r->GetSpellBook().GetMainSpell(3022))flat+=Sum(effects,1082);
    }
    if(caster==r){
        if(AnyAura(r,{30150}))rate+=Sum(effects,1032);
        if(AnyAura(r,{10460,10461,10462}))flat+=Sum(effects,1078);
        if(AnyAura(r,{20520,20521,20522}))flat+=Sum(effects,1099);
        if(auto* state=Existing(r)){if(Now()<state->steedUntil)flat+=Sum(effects,1126);
            if(Now()<state->flatUntil)flat+=state->flat;if(Now()<state->holyUntil&&state->holy>0)flat+=g_Random(state->holy+1)/(b->GetSpellAttr(satMaxTargetCount)>1?4:1);}
        if((OwnedAura(target,32050,r->GetObjID())||OwnedAura(target,32051,r->GetObjID()))&&Proc(r,1148,Sum(effects,1148),b))rate+=Policy("MindCurseDamageRate");
        if(family==3207&&spell!=32070&&Proc(r,1150,Sum(effects,1150),b)){rate+=Policy("SoulDestructionDamageRate");bulletProcs[b]|=1;}
    }
    const int before=b->GetEffectValue();b->SetEffectValue(int(std::clamp<INT64>(INT64(Scale(before,rate))+(std::max)(0,flat),0,2147483647)));
    if(Evidence(r))INF("WS dragon outgoing owner=%u actor=%u target=%u spell=%d serial=%d effect=%d before=%d rate=%d flat=%d after=%d",r->GetObjID(),caster->GetObjID(),target->GetObjID(),spell,b->GetSpellSerial(),b->GetEffectSerial(),before,rate,flat,b->GetEffectValue());
}
void Incoming(CBullet* b){
    if(!b||b->GetBulletType()!=betDamage||b->GetEffectValue()<=0)return;auto* target=b->GetTarget();auto* caster=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());
    auto* r=Player(target)?static_cast<CRole*>(target):nullptr;if(!r||!caster)return;const auto& effects=ActiveFor(r);int reduce=0,flat=0;
    for(const auto& e:effects){const auto* s=Spec(e.id);if(!s)continue;
        if(s->semantic>=2001&&s->semantic<=2057&&s->semantic!=2030&&s->semantic!=2031&&s->semantic!=2032&&s->semantic!=2040&&s->semantic!=2047&&SameFamily(*s,DamageSpell(b)))reduce+=Magnitude(e.value);
    }
    if(Pet(caster)){const int family=Family(b->GetSpellID());if(family==3203)reduce+=Magnitude(Sum(effects,2051));else if(static_cast<CNpc*>(caster)->GetPetType()==2||static_cast<CNpc*>(caster)->GetPetType()==4)reduce+=Magnitude(Sum(effects,2022));else reduce+=Magnitude(Sum(effects,2023));}
    const bool physical=IsPhysicalSpellAttack(b->GetSpellAttr(satAttackType));reduce+=Magnitude(Sum(effects,physical?2030:2031));
    if(Player(caster)&&Slowed(caster))reduce+=Magnitude(Sum(effects,2040));
    reduce+=DashReduction(r,effects);
    if(Player(caster)&&physical&&AnyAura(r,{30090,30091,30140}))reduce+=Magnitude(Sum(effects,1102));
    // Buff bonuses belong to the caster of the real native shield. Self cast
    // doubles1027/1028 exactly as described, and another player's dragon
    // entries are never read through the recipient's inventory.
    for(int type=auetNone;type<auetTotal;++type){auto* a=r->GetAuraList().BeginAura(type);while((a=r->GetAuraList().NextAura(type,a))!=nullptr){if(a->NeedRemove())continue;
        if((a->GetID()==30060&&!physical&&Player(caster))||(a->GetID()==30070&&physical)){auto* owner=CGameWorld::GetInstance().FindRole(a->GetCasterID());if(owner)flat+=Magnitude(Sum(ActiveFor(owner),a->GetID()==30060?1027:1028))*(owner==r?2:1);}
    }}
    auto mark=marks.find({caster->GetObjID(),r->GetObjID()});if(mark!=marks.end()){if(mark->second.actor==caster&&mark->second.owner==r&&Now()<mark->second.until)flat+=Magnitude(mark->second.value);else marks.erase(mark);}
    const int before=b->GetEffectValue();int damage=(std::max)(0,Scale(before,-std::clamp(reduce,0,10000))-flat);int absorbed=0;
    if(auto* state=Existing(r))if(Now()<state->shieldUntil&&state->shield>0){absorbed=(std::min)(damage,state->shield);state->shield-=absorbed;damage-=absorbed;}
    b->SetEffectValue(damage);
    if(Evidence(r))INF("WS dragon incoming owner=%u actor=%u spell=%d serial=%d effect=%d before=%d reduce=%d flat=%d absorbed=%d after=%d dash=%d",r->GetObjID(),caster->GetObjID(),b->GetSpellID(),b->GetSpellSerial(),b->GetEffectSerial(),before,reduce,flat,absorbed,damage,DashFamily(r));
    if(Player(caster)&&Sum(effects,1050)&&Gate(r,1050,10000)){auto& state=State(r);state.speed=Sum(effects,1050);state.speedUntil=Now()+CONVERT_TIME(3000);EffectTick(r);}
}
void Healing(CBullet* b){if(!b||b->GetBulletType()!=betHeal)return;auto* caster=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Owner(caster);if(!r||r!=caster)return;const int f=Family(b->GetSpellID());if(f==3002||f==3012){const int before=b->GetEffectValue(),rate=Sum(ActiveFor(r),f==3002?1022:1030);b->SetEffectValue(Scale(before,rate));if(Evidence(r))INF("WS dragon heal owner=%u target=%u spell=%d effect=%d before=%d rate=%d after=%d",r->GetObjID(),b->GetTarget()?b->GetTarget()->GetObjID():0,b->GetSpellID(),f==3002?1022:1030,before,rate,b->GetEffectValue());}}
void AfterHit(CBullet* b,int actualDamage){
    if(!b||IsEffectDamage(b)||b->GetEffectFlag().CheckFlag(sfbMiss)||b->GetEffectFlag().CheckFlag(sfbDodge)||b->GetEffectFlag().CheckFlag(sfbImmune))return;auto* caster=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* r=Owner(caster);auto* target=b->GetTarget();if(!r||!target)return;const auto& effects=ActiveFor(r);const int family=Family(b->GetSpellID());
    if(caster==r){
        for(const auto* entry:AuraProcs()){const auto& s=*entry;
            // Authored source children prevent an attached damage aura from
            // recursively reapplying itself. Green poison uses34002/30041,
            // whose public family alone does not identify the green cast.
            const bool source=s.bound.empty()?SameFamily(s,b->GetSpellID()):Contains(s.bound,b->GetSpellID());
            if(!source||(s.semantic==1124&&!b->IsTargetLocked())||!Target(s.target,target)||!Proc(r,s.semantic,Value(effects,s.id),b))continue;ApplyProcAction(r,target,b,s);
        }
        const int hitEffect=family==1038?1007:family==1208?1122:(family==1531||family==1535||family==1539)?1103:0;
        if(hitEffect&&Sum(effects,hitEffect)){
            auto& h=hitCooldowns[{r->GetObjID(),b->GetSpellSerial(),b->GetCastSerial(),hitEffect}];h.owner=r;h.ready=Now()+1;h.disqualified|=!Wild(target);
            h.spell=hitEffect==1007?1038:hitEffect==1122?1208:1538;h.group=hitEffect==1122?4:0;
            if(hitEffect==1103){h.milliseconds=7000;h.chance=Sum(effects,1103);}else h.milliseconds+=(std::max)(0,Sum(effects,hitEffect));
        }
        if(actualDamage>0&&family==3210&&Sum(effects,1153)){marks[{target->GetObjID(),r->GetObjID()}]={target,r,Now()+CONVERT_TIME(Policy("SpiritLockDurationMs")),Sum(effects,1153)};if(Evidence(r))INF("WS dragon mark owner=%u target=%u value=%d duration=%d",r->GetObjID(),target->GetObjID(),Sum(effects,1153),Policy("SpiritLockDurationMs"));}
        if(actualDamage>0&&b->GetSpellID()!=32070&&(bulletProcs[b]&1))Trigger(caster,target,32070,b->GetSpellLevel());
        if(actualDamage>0&&family==3209&&b->GetSpellID()!=32099&&Wild(target)&&Proc(r,1152,Sum(effects,1152),b))Trigger(caster,target,32099,b->GetSpellLevel());
        if(actualDamage>0&&family==2549&&b->GetSpellID()!=25494&&b->GetSpellID()!=25495&&Wild(target)&&Proc(r,1019,Sum(effects,1019),b))Trigger(caster,target,25494,b->GetSpellLevel());
        if(actualDamage>0&&family==2050&&b->GetSpellID()!=20500&&b->GetSpellID()!=20501&&Proc(r,1097,Sum(effects,1097),b))Trigger(caster,target,20500,b->GetSpellLevel());
    }else if(actualDamage>0&&family==3203&&b->GetSpellID()!=32037&&Proc(r,1146,Sum(effects,1146),b))Trigger(caster,target,32037,b->GetSpellLevel());
}
void Committed(CCharacter* caster,CSpell* spell){
    cqyh::excellent::Committed(caster,spell);
    if(IsCopySpell(caster,spell)||!caster||!spell||caster->GetObjType()!=otRole||caster->IsDead())return;auto* r=static_cast<CRole*>(caster);auto* instance=static_cast<CSpellInstance*>(spell);const auto& effects=ActiveFor(r);
    if(effects.empty()){if(auto* old=Existing(r)){old->lastSerial=instance->GetSpellSerial();old->lastCast=instance->GetCastSerial();old->lastSpell=spell->GetID();}return;}auto& state=State(r);
    if(state.lastSerial==instance->GetSpellSerial()&&state.lastCast==instance->GetCastSerial()&&state.lastSpell==spell->GetID())return;
    state.lastSerial=instance->GetSpellSerial();state.lastCast=instance->GetCastSerial();state.lastSpell=spell->GetID();const int family=Family(spell->GetID());
    if(Proc(r,2047,Sum(effects,2047))&&Gate(r,2047,10000))Shield(r,Policy("ShieldDurationMs"));
    if(family==3211&&Proc(r,1154,Sum(effects,1154)))Shield(r,3000);
    if(family==3212&&Sum(effects,1155)){state.flat=Sum(effects,1155);state.flatUntil=Now()+CONVERT_TIME(Policy("PhantomDamageDurationMs"));}
    if((family==2554&&Sum(effects,1080))||(family==1545&&Sum(effects,1084))){state.flat=Sum(effects,family==2554?1080:1084);state.flatUntil=Now()+CONVERT_TIME(5000);}
    const int holyEffect=family==1049?1105:family==3025?1107:family==1547?1108:family==2057?1109:family==1214?1128:family==3214?1157:0;
    if(holyEffect&&Sum(effects,holyEffect)){state.holy=Sum(effects,holyEffect);state.holyUntil=Now()+CONVERT_TIME(15000);}
    if(Evidence(r))INF("WS dragon committed owner=%u spell=%d family=%d serial=%d cast=%d flat=%d flatuntil=%d holy=%d holyuntil=%d now=%d",r->GetObjID(),spell->GetID(),family,instance->GetSpellSerial(),instance->GetCastSerial(),state.flat,state.flatUntil,state.holy,state.holyUntil,Now());
}
void CooldownWritten(CCharacter* caster,CSpell* spell){cqyh::excellent::CooldownWritten(caster,spell);if(IsCopySpell(caster,spell)||!caster||!spell||caster->GetObjType()!=otRole)return;auto* r=static_cast<CRole*>(caster);const auto& effects=ActiveFor(r);const int family=Family(spell->GetID());
    if(effects.empty())return;std::map<int,int> values;for(const auto& e:effects)values[e.id%100000]+=e.value;
    for(const auto& e:values){const auto* entry=Spec(e.first);if(!entry)continue;const auto& s=*entry;const int value=e.second;if(s.family!=family||!value)continue;
        if((s.flags&8)||s.semantic==1156)ReduceCooldown(r,s.cdSpell?s.cdSpell:family,s.cdGroup,(std::max)(0,value));
        if(s.flags&64&&Proc(r,s.semantic,value))ReduceCooldown(r,s.cdSpell,s.cdGroup,0,true);
    }
}
void AuraPrepared(CAuraInstance* aura,CCharacter* caster,CCharacter* target){
    if(!aura||!caster||!target)return;auto* r=Owner(caster);if(!r)return;int duration=0;
    if(caster==r&&target==r&&aura->GetSpellID()==1212&&aura->GetID()>=12126&&aura->GetID()<=12128&&Sum(ActiveFor(r),1126)>0){State(r).steedUntil=Now()+CONVERT_TIME(8000);if(Evidence(r))INF("WS dragon steedexit owner=%u aura=%d duration=8000 until=%d",r->GetObjID(),aura->GetID(),State(r).steedUntil);}
    for(const auto& e:ActiveFor(r)){const auto* s=Spec(e.id);if(s&&(s->flags&1)&&Contains(s->auras,aura->GetID()))duration+=e.value;}
    const int remain=int(aura->GetRemainFrm()),poolBefore=aura->GetExtraParam()->m_nX[0];if(duration>0&&remain>0&&remain<0x3fffffff)aura->ResetFrm(remain+CONVERT_TIME(duration),aura->GetIntervalFrm(),TRUE);
    if(aura->GetID()>=12090&&aura->GetID()<=12093){const int shield=Sum(ActiveFor(r),1123);if(shield>0)aura->GetExtraParam()->m_nX[0]+=shield;}
    if(Evidence(r))INF("WS dragon auraprepare owner=%u target=%u aura=%d spell=%d before=%d durationms=%d after=%d poolbefore=%d poolafter=%d",r->GetObjID(),target->GetObjID(),aura->GetID(),aura->GetSpellID(),remain,duration,int(aura->GetRemainFrm()),poolBefore,aura->GetExtraParam()->m_nX[0]);
}
void AuraApplied(CAuraInstance* aura,CCharacter* caster,CCharacter* target){
    cqyh::excellent::AuraApplied(aura,caster,target);
    if(!aura||!caster||!target)return;
    if(aura->GetID()==30040&&Player(target)){auto* source=Owner(caster);if(source==caster&&Proc(source,1024,Sum(ActiveFor(source),1024))){
        auto* data=CSpellConfig::GetInstance().FindAuraTemplate(34001);if(!data){CRI("WS dragon missing real second-green template34001");}else{
            auto* extra=target->AppendAura(data,caster,caster->GetObjID(),aura->GetExtraParam(),0,1,aura->GetSpellID(),aura->GetSpellLevel());
            if(Evidence(source))INF("WS dragon greenextra owner=%u target=%u primary=30040 secondary=34001 applied=%d",source->GetObjID(),target->GetObjID(),int(extra!=nullptr));
        }
    }}
    if(!Wild(target)||static_cast<CNpc*>(target)->GetNpcData()->nQuality>=6||weakened.count(aura))return;
    const int effect=aura->GetID()==30110||aura->GetID()==30111?1029:0;auto* r=Owner(caster);if(!effect||!r)return;
    const int rate=-std::clamp(Magnitude(Sum(ActiveFor(r),effect)),0,10000);if(!rate)return;const int attackBefore=target->GetAttr(catMaxPhyAtk);
    for(int attr:{catPhyAtk,catMaxPhyAtk,catMagAtk,catMaxMagAtk,catTaoAtk,catMaxTaoAtk,catStabAtk,catMaxStabAtk,catArcheryAtk,catMaxArcheryAtk})target->GetAttrList().AddAttrB(target,attr,rate);
    weakened[aura]={target,target->GetObjID(),rate};if(Evidence(r))INF("WS dragon weaken owner=%u target=%u aura=%d effect=%d rate=%d before=%d after=%d",r->GetObjID(),target->GetObjID(),aura->GetID(),effect,rate,attackBefore,target->GetAttr(catMaxPhyAtk));
}
void AuraRemoved(CAuraInstance* aura,CCharacter* target){cqyh::excellent::AuraRemoved(aura,target);cqyh::equipment_extra::AuraRemoved(aura,target);DetachProc(aura);auto i=weakened.find(aura);if(i==weakened.end())return;const auto old=i->second;weakened.erase(i);if(!target||old.target!=target||old.id!=target->GetObjID())return;for(int attr:{catPhyAtk,catMaxPhyAtk,catMagAtk,catMaxMagAtk,catTaoAtk,catMaxTaoAtk,catStabAtk,catMaxStabAtk,catArcheryAtk,catMaxArcheryAtk})target->GetAttrList().AddAttrB(target,attr,-old.rate);}
void Summoned(CRole* owner,CNpc* summon,int){if(!owner||!summon||summon->GetHostID()!=owner->GetObjID())return;auto& s=summons[{owner->GetObjID(),summon->GetObjID()}];if(s.actor!=summon)s=SummonState{};s.actor=summon;s.owner=owner;s.actorID=summon->GetObjID();s.ownerID=owner->GetObjID();RefreshSummon(s);}
void CrystalConsumed(CCharacter* owner,int consumed){auto* r=Owner(owner);if(!r||consumed<=0)return;if(Proc(r,1147,Sum(ActiveFor(r),1147))){const int before=r->GetMp();const INT64 recovered=std::clamp<INT64>(INT64(r->GetAttr(catMaxMp))*Policy("CrystalManaRecoveryRate")/10000,0,2147483647);const int gain=int((std::min)((std::max)(INT64(0),INT64(r->GetAttr(catMaxMp))-before),(std::max)(INT64(1),recovered)));r->ChangeMp(gain);if(Evidence(r))INF("WS dragon crystal owner=%u consumed=%d before=%d after=%d",r->GetObjID(),consumed,before,r->GetMp());}}
void ResetBullet(CBullet* bullet){cqyh::excellent::ResetBullet(bullet);bulletProcs.erase(bullet);damageSource.erase(bullet);}
bool IsEffectDamage(CBullet* bullet){return bullet&&(IsDamageCopy(bullet)||cqyh::excellent::IsCopy(bullet));}
bool IsEffectCopy(CCharacter* actor,CSpell* spell){return IsCopySpell(actor,spell)||cqyh::excellent::IsCopySpell(actor,spell);}
void CreatedBullet(CBullet* bullet,CCharacter* actor){cqyh::excellent::CreatedBullet(bullet,actor);if(copyDepth&&actor&&actor->GetObjID()==copyOwner&&bullet&&bullet->GetSpellID()==copyVisual){bulletProcs[bullet]|=128;damageSource[bullet]=copySource;}}
void ResetAura(CAuraInstance* aura){cqyh::excellent::ResetAura(aura);DetachProc(aura);weakened.erase(aura);}
int DotDamage(CAuraInstance* aura,CCharacter* caster,CCharacter* target,int damage){
    if(!aura||!caster||!target||damage<=0)return damage;auto* owner=Owner(caster);const int before=damage;int rate=0,reduce=0,absorbed=0;
    int family=Family(aura->GetSpellID()?aura->GetSpellID():aura->GetID());if(family==3400)family=3004;
    if(owner&&owner==caster)for(const auto& e:ActiveFor(owner)){const auto* s=Spec(e.id);if(!s)continue;
        if(DamageSemantic(s->semantic)&&s->family==family&&Target(s->target,target))rate+=e.value;
        if(!s->maps.empty()&&Wild(target)&&target->GetScene()&&Contains(s->maps,target->GetScene()->GetSceneTempID()))rate+=e.value;
    }
    if(Player(target)){auto* r=static_cast<CRole*>(target);const auto& effects=ActiveFor(r);for(const auto& e:effects){const auto* s=Spec(e.id);if(!s)continue;
        if(s->semantic>=2001&&s->semantic<=2057&&s->semantic!=2030&&s->semantic!=2031&&s->semantic!=2032&&s->semantic!=2040&&s->semantic!=2047&&s->family==family)reduce+=Magnitude(e.value);
    }
        reduce+=Magnitude(Sum(effects,IsPhysicalSpellAttack(aura->GetAttr(aatAttackType))?2030:2031));reduce+=DashReduction(r,effects);
        damage=Scale(Scale(damage,rate),-std::clamp(reduce,0,10000));
        if(auto* state=Existing(r))if(Now()<state->shieldUntil&&state->shield>0){absorbed=(std::min)(damage,state->shield);state->shield-=absorbed;damage-=absorbed;}
        if(Evidence(owner)||Evidence(r)){auto* trace=Evidence(owner)?owner:r;INF("WS dragon dot owner=%u actor=%u target=%u spell=%d aura=%d before=%d rate=%d reduce=%d absorbed=%d after=%d",trace->GetObjID(),caster->GetObjID(),target->GetObjID(),aura->GetSpellID(),aura->GetID(),before,rate,reduce,absorbed,damage);}return damage;
    }const int after=Scale(damage,rate);if(Evidence(owner))INF("WS dragon dot owner=%u actor=%u target=%u spell=%d aura=%d before=%d rate=%d reduce=0 absorbed=0 after=%d",owner->GetObjID(),caster->GetObjID(),target->GetObjID(),aura->GetSpellID(),aura->GetID(),before,rate,after);return after;
}
int HotHealing(CAuraInstance* aura,CCharacter* caster,int healing){if(!aura||!caster||healing<=0)return healing;auto* owner=Owner(caster);if(!owner||owner!=caster)return healing;const int family=Family(aura->GetSpellID()?aura->GetSpellID():aura->GetID());const int rate=family==3002||family==3012?Sum(ActiveFor(owner),family==3002?1022:1030):0;const int after=family==3002||family==3012?Scale(healing,rate):healing;if(Evidence(owner))INF("WS dragon hot owner=%u actor=%u spell=%d aura=%d before=%d rate=%d after=%d",owner->GetObjID(),caster->GetObjID(),aura->GetSpellID(),aura->GetID(),healing,rate,after);return after;}
void ElementTriggered(CCharacter* owner){auto* r=Owner(owner);if(!r||r!=owner)return;const int holy=Sum(ActiveFor(r),1106);if(!holy)return;auto& state=State(r);state.holy=holy;state.holyUntil=Now()+CONVERT_TIME(15000);}
}}
