#include "stdafx.h"
#include "warrior_skills.h"
#include "warrior_attack_trace.h"
#include "role.h"
#include "spell_set.h"
#include "spell_config.h"
#include "spell_instance.h"
#include "spell_bullet.h"
#include "game_world.h"
#include "modifier_tree.h"
#include "aura_def.h"
#include "class_skill_extra.h"
#include "npc.h"
#include "region.h"
#include "message_handler.h"
#include "trade.h"
#include "stall.h"
#include <map>
#include <set>
#include <vector>
namespace cqyh { namespace warrior {
namespace {
CSpell* Learned(CCharacter* owner,int id)
{
    if(!owner || owner->GetObjType()!=otRole || static_cast<CRole*>(owner)->GetClass()!=clsWarrior)return nullptr;
    CSpellSet* set=owner->GetSpellBook().GetSpellSet(id);
    return set && set->GetLevel()>=0?set->GetSpell():nullptr;
}
CAuraInstance* Ward(CCharacter* owner)
{
    if(!owner)return nullptr;
    for(int id=10460;id<=10462;++id)if(CAuraInstance* state=owner->GetFirstAura(id))return state;
    return nullptr;
}
CAuraInstance* Bell(CCharacter* owner)
{
    if(!owner)return nullptr;
    for(int id=10470;id<=10473;++id)if(CAuraInstance* state=owner->GetFirstAura(id))return state;
    return nullptr;
}
std::map<CBullet*,int>& LeechRates()
{
    static auto* rates=new std::map<CBullet*,int>();return *rates;
}
std::map<CBullet*,int>& PowerBonuses()
{
    static auto* bonuses=new std::map<CBullet*,int>();return *bonuses;
}
bool SwordAttack(int id)
{
    return id==1030 || (id>=1430 && id<=1437) || id==1450 || id==1451;
}
int BellExit(CCharacter* owner)
{
    CAuraInstance* state=owner?owner->GetPendingAura():nullptr;CSpell* skill=Learned(owner,1047);
    if(!skill || owner->IsDead() || !state || state->GetID()<10470 || state->GetID()>10473 || state->GetStackCount()<=0)return mrcFalse;
    const UINT32 remaining=state->GetRemainFrm();
    // Only natural expiry refunds unused souls. GetRemainFrm is unsigned.
    if(remaining>0 && remaining<=static_cast<UINT32>(state->GetDurationFrm()))return mrcFalse;
    const INT32 refund=CONVERT_TIME(5000*state->GetStackCount());INT32 delta=-refund;
    owner->ChangeCooldown(MakeCoolDownID(COOLDOWN_SPELL,1047),delta);
    for(int i=0;i<skill->GetData()->m_nCdGrpCount;++i)
    {delta=-refund;owner->ChangeCooldown(MakeCoolDownID(COOLDOWN_GROUP,skill->GetData()->m_CdGrp[i].m_nCdGrpID),delta);}
    return mrcTrue;
}
}
namespace {
struct AutoBellState {CRole* owner{};int next{};};
std::map<UINT32,AutoBellState> autoBells;
}
void ForgetAutoBell(CRole* role){if(role)autoBells.erase(role->GetObjID());}
void AutoBell(CRole* role) {
    if(!role||role->GetClass()!=clsWarrior)return;
    if(!(static_cast<unsigned>(role->GetClientVariable(103))&(1u<<5))){ForgetAutoBell(role);return;}
    if(role->GetState()!=rsPlaying||role->IsLoading()||role->IsDead()||role->GetHp()<=0
        ||!role->GetScene()||role->IsFreeMode()||role->GetTrade()->IsTrading()
        ||role->GetStall()->GetStallState()!=essNotOpen||!CGameWorld::GetInstance().CanCast())return;
    // Do not interrupt a real cast, a manual cached request, or any movement.
    if(role->IsCasting()||role->GetPendingSpell()||role->HasCachedSpell()
        ||role->GetMoveState()!=CMS_STAND||role->GetFlag().CheckFlag(cfOnMount))return;
    if(CAuraInstance* state=Bell(role))if(!state->NeedRemove()&&state->GetStackCount()>0)return;
    CSpell* spell=Learned(role,1047);
    if(!spell||spell->GetAttr(satCastType)!=spctActive||!role->IsSpellCooldownReady(spell))return;
    auto& state=autoBells[role->GetObjID()];
    if(state.owner!=role){state=AutoBellState{};state.owner=role;}
    const int now=CGameWorld::GetInstance().GetGameFrame();if(now<state.next)return;
    state.next=now+CONVERT_TIME(2000);
    const int result=role->CastSpell(spell,role,role->GetX(),role->GetY(),role->GetZ());
    if(result!=errSuccess)return;
    state.next=now+CONVERT_TIME(500);
    if(auto* cast=role->GetCastingSpell())if(auto* set=role->GetSpellBook().GetSpellSet(1047))
        set->RecordNextSpell(role,cast->GetAttr(satNextSpell),cast->GetResetTimeFrm());
}
bool SmartHalfMoon(CCharacter* owner) {
    // Actual GamePlayData AssistSpellSeverStore mapping: SkillData -> variable89.
    return owner&&owner->GetObjType()==otRole&&static_cast<CRole*>(owner)->GetClass()==clsWarrior
        &&(static_cast<unsigned>(static_cast<CRole*>(owner)->GetClientVariable(89))&(1u<<1))!=0;
}
bool MultipleHalfMoonEnemies(CCharacter* owner) {
    if(!owner||!owner->GetRegion())return false;int count=0;
    auto visit=[&](CNpc* npc)->BOOL {
        if(count>=2)return FALSE;
        if(npc&&!npc->IsDeleteSelf()&&!npc->IsDead()&&npc->GetHp()>0&&!npc->GetHostID()
            &&npc->GetScene()==owner->GetScene()&&owner->CanAttack(npc)
            &&llabs(npc->GetX()-owner->GetX())<=2*GRID_WIDTH
            &&llabs(npc->GetY()-owner->GetY())<=2*GRID_WIDTH)++count;
        return count<2;
    };
    auto region=[&](CRegion* r)->BOOL {return count>=2?FALSE:r->TraverseNpc(visit);};
    owner->GetRegion()->Traverse9Region(region);return count>=2;
}
// Give the client the same switch aura as manual Half Moon before it
// predicts a swing. Never remove a manually activated instance.
static void SyncHalfMoon(CCharacter* owner,bool multiple)
{
    constexpr int automaticMark=0x484d4e;
    if(auto* moon=owner->GetFirstAura(10340)){
        INT32 marker=0;
        if(!multiple&&!moon->NeedRemove()&&moon->GetExtraData(0,marker)&&marker==automaticMark)
            owner->RemoveAura(moon,TRUE);
        return;
    }
    if(!multiple||!Learned(owner,1432))return;
    auto* mode=Learned(owner,1034);
    auto* data=CSpellConfig::GetInstance().FindAuraTemplate(10340);
    if(!mode||!data)return;
    if(auto* moon=owner->AppendAura(data,owner,owner->GetObjID(),mode->GetExParam(),
            CONVERT_TIME(7200000),1,1034,mode->GetLevel()))
        moon->SetExtraData(0,automaticMark);
}
void TickHalfMoon(CRole* role)
{
    if(!role||role->GetClass()!=clsWarrior||role->GetState()!=rsPlaying||role->IsLoading()
        ||!role->GetScene()||role->IsDead()||role->GetHp()<=0)return;
    // Stagger scans across frames. Do not toggle in the middle of a cast.
    if(((CGameWorld::GetInstance().GetGameFrame()+role->GetObjID())&3u)!=0
        ||role->IsCasting()||role->GetPendingSpell())return;
    const bool enabled=SmartHalfMoon(role)&&Learned(role,1034)&&Learned(role,1432)
        &&!role->IsFreeMode()&&!role->GetFlag().CheckFlag(cfOnMount)
        &&!role->GetTrade()->IsTrading()&&role->GetStall()->GetStallState()==essNotOpen;
    if(enabled||role->GetFirstAura(10340))
        SyncHalfMoon(role,enabled&&MultipleHalfMoonEnemies(role));
}
CSpell* SelectAttack(CCharacter* owner,CSpell* requested)
{
    if(!requested||!SwordAttack(requested->GetID())||!Learned(owner,1030))return requested;
    const auto active=[&](int aura)->CAuraInstance* {auto* state=owner->GetFirstAura(aura);return state&&!state->NeedRemove()?state:nullptr;};
    const bool smart=SmartHalfMoon(owner);const bool multiple=smart&&MultipleHalfMoonEnemies(owner);
    SyncHalfMoon(owner,multiple);
    CSpellSet* power=owner->GetSpellBook().GetSpellSet(1032);
    const bool powerReady=power&&power->GetLevel()>=0&&power->GetEquipSlot()>=qssPassiveBegin&&power->GetEquipSlot()<qssPassiveEnd
        &&owner->GetAttr(catPHitCountDown)-1==owner->GetAttr(catPHitNum);
    // Shipping selects and locally plays a legal child BEFORE uploading it.
    // Replacing that child with another ready proc makes its same-serial
    // server prepare search for an instance the client never created.
    // Only the selected swing's own cost applies. The preparation paid separately.
    const auto affordable=[owner](CSpell* child){
        if(auto* parent=owner->GetSpellBook().GetSpellSet(child->GetAttr(satSwitchSpell))){
            child=CSpellConfig::GetInstance().FindSpellTemplate(child->GetID(),parent->GetLevel(),parent->GetRuneSlot());
            if(!child)return false;
        }
        INT64 cost=child->GetConsumeAttr(satInitialCostValue)+child->GetConsumeAttr(satModifierCostValue);
        cost+=INT64(child->GetConsumeAttr(satInitialCostValuePct)+child->GetConsumeAttr(satModifierCostValuePct))*owner->GetAttr(catMaxMp)/RATE_MAX;
        return cost<=owner->GetMp();
    };
    const int requestedID=requested->GetID();
    if(requestedID==1430&&powerReady)if(CSpell* child=Learned(owner,1430))return child;
    const int prepared[][3]={{10330,1431,1033},{10340,1432,1034},{10360,1433,1036},
        {10380,1434,1038},{10420,1435,1042},{10430,1436,1043},{10490,1437,1049},
        {10500,1450,1050},{10510,1451,1051}};
    for(const auto& state:prepared){
        if(requestedID!=state[1]||!active(state[0])||!Learned(owner,state[2]))continue;
        if(requestedID==1431&&multiple&&active(10340)&&Learned(owner,1034)){
            // A queued thrust can predate the automatic switch. Keep the
            // original thrust if the new swing cannot pay its own cost.
            if(auto* group=Learned(owner,1432);group&&affordable(group))continue;
        }
        CSpell* child=Learned(owner,requestedID);if(!child)continue;
        if(!affordable(child))continue;
        return child; // Normal CastSpell validation still checks costs/CD/target.
    }
    // Re-evaluate hidden children as well as1030. A consumed proc/preparation
    // cannot leave held attack submitting the same now-invalid child forever.
    int id=powerReady?1430:0;
    if(!id){
        const int states[][2]={{10510,1451},{10500,1450},{10490,1437},{10430,1436},
            {10420,1435},{10380,1434},{10360,1433},{10340,1432},{10330,1431}};
        for(const auto& state:states){
            if(state[1]==1432&&!Learned(owner,1034))continue;
            if(!active(state[0]))continue;
            CSpell* child=Learned(owner,state[1]);if(!child)continue;
            if(!affordable(child))continue;
            id=state[1];break;
        }
    }
    CSpell* child=Learned(owner,id?id:1030);
    return child?child:requested;
}
int OnCast(CCharacter* owner,int family,int phase)
{
// Both successful Divine Body rolls enter here, before the swing clock
    // is sampled. The shared notice (10383) is also used by other runes.
    if(family==1038 && phase==10387){
        auto* cast=owner?owner->GetPendingSpell():nullptr;
        if(!cast || cast->GetID()!=1434 || cast->GetRuneSlot()!=2 || !Learned(owner,1038))
            return mrcFalse;
        const auto equipped=[&](int id,int rune){
            auto* set=owner->GetSpellBook().GetSpellSet(id);
            return set && set->GetLevel()>=0 && set->GetRuneSlot()==rune;
        };
        const bool combo=equipped(1032,4)||equipped(1033,2)||equipped(1036,2);
        auto* aura=CSpellConfig::GetInstance().FindAuraTemplate(10387);
        if(!aura)return mrcFalse;
        // Aura copies the exact deltas so expiry never rechecks changed gear.
        ExtraParam stats={};
        stats.m_nX[0]=combo?2:1; // attack speed
        stats.m_nX[1]=5;         // physical defence, both bounds
        stats.m_nX[2]=combo?5:0; // physical attack, both bounds
        auto* applied=owner->AppendAura(aura,owner,owner->GetObjID(),&stats,0,1,1434,cast->GetLevel());
        if(applied && cqyh::warrior_trace::Enabled())
            INF("[DivineBody] role=%u serial=%d combo=%d speed=%d defence=%d attack=%d duration=%d",
                owner->GetObjID(),cast->GetSpellSerial(),int(combo),stats.m_nX[0],stats.m_nX[1],
                stats.m_nX[2],applied->GetDurationFrm());
        return applied?mrcTrue:mrcFalse;
    }
    if(family==1032 && (phase==14304||phase==10321||phase==10322||phase==14307||phase==14309)){
        CSpellInstance* cast=owner?owner->GetPendingSpell():nullptr;
        if(!cast||cast->GetID()!=1430||owner->IsDead())return mrcFalse;
        CSpell* effect=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(phase,cast->GetLevel(),0);
        if(!effect)return mrcFalse;
        CSpellInstance visual;
        if(visual.Init(effect,owner,owner->GetObjID(),CGameWorld::GetInstance().GetGameFrame(),owner->GetX(),owner->GetY(),owner->GetZ())!=errSuccess)return mrcFalse;
        visual.ResetTimeParam();
        if(visual.GetScanner().Init(owner,effect,owner->GetFaceDirection())!=errSuccess)return mrcFalse;
        visual.GetScanner().SetCenterPt(owner->GetX(),owner->GetY(),owner->GetZ());
        visual.GetScanner().SetTargetPt(owner->GetX(),owner->GetY(),owner->GetZ());
        CCliMessageHandler::GetInstance().DoCharPrepareSpell(owner,&visual,0,owner->GetX(),owner->GetY(),owner->GetZ(),owner->GetWeaponType());
        CCliMessageHandler::GetInstance().DoCharCastSpell(owner,&visual,owner);
        return mrcTrue;
    }

    const int mark=family==1042?10420:family==1043?10430:family==1049?10490:family==1050?10500:family==1051?10510:0;
    if(mark)
    {
        CSpell* skill=Learned(owner,family);if(!skill || owner->IsDead())return mrcFalse;
        if(family==1042&&phase==4){
            CSpellInstance* cast=owner->GetPendingSpell();
            if(!cast||cast->GetID()!=1435)return mrcFalse;
            const int visuals[]={10420,10422,10425};
            CSpell* effect=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(visuals[g_Max(0,g_Min(2,cast->GetRuneSlot()))],cast->GetLevel(),0);
            if(!effect)return mrcFalse;
            // Cosmetic95/96 only: no CastInstantSpell, MP/CD, events, damage,
            // attack cache or replacement of the live swing instance.
            CSpellInstance visual;
            if(visual.Init(effect,owner,owner->GetObjID(),CGameWorld::GetInstance().GetGameFrame(),owner->GetX(),owner->GetY(),owner->GetZ())!=errSuccess)return mrcFalse;
            visual.ResetTimeParam();
            if(visual.GetScanner().Init(owner,effect,owner->GetFaceDirection())!=errSuccess)return mrcFalse;
            visual.GetScanner().SetCenterPt(owner->GetX(),owner->GetY(),owner->GetZ());
            visual.GetScanner().SetTargetPt(owner->GetX(),owner->GetY(),owner->GetZ());
            CCliMessageHandler::GetInstance().DoCharPrepareSpell(owner,&visual,owner->GetObjID(),owner->GetX(),owner->GetY(),owner->GetZ(),owner->GetWeaponType());
            CCliMessageHandler::GetInstance().DoCharCastSpell(owner,&visual,owner);
            return mrcTrue;
        }
        CAuraInstance* state=owner->GetFirstAura(mark);
        if(phase==2)return state?mrcTrue:mrcFalse;
        if(phase==3)
        {
            if(!state)return mrcFalse;
            CSpellInstance* cast=owner->GetPendingSpell();
            if(family==1042 && cast && cast->GetID()==1435 && cast->GetRuneSlot()==1)
            {
                const bool strong=g_Random(100)<g_Max(0,g_Min(100,cast->GetExParam()->m_nX[2]));
                cast->SetX(3,strong?1:0);
                if(strong)
                {
                    cast->SetAttr(satRangeType,sprtGridMultiLine);cast->SetAttr(satRangeParam1,3);
                    cast->SetAttr(satRangeParam2,3);cast->SetAttr(satMaxTargetCount,10);
                    cast->GetScanner().ResetScanner(cast);
                }
            }
            if(family!=1051)owner->RemoveAura(state,TRUE);
            return mrcTrue;
        }
        if(state){owner->RemoveAura(state,TRUE);return mrcTrue;}
        CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(mark);if(!data)return mrcFalse;
        const int ms=family==1042?25000:family==1043?15000:family==1049?40000:family==1050?10000:7200000;
        return owner->AppendAura(data,owner,owner->GetObjID(),skill->GetExParam(),CONVERT_TIME(ms),1,family,skill->GetLevel())?mrcTrue:mrcFalse;
    }
    if(family==1047 && phase==1)return BellExit(owner);
    CSpell* learned=Learned(owner,family);if(!learned || owner->IsDead() || (family!=1046 && family!=1047))return mrcFalse;
    CSpell* snapshot=owner->GetPendingSpell();if(!snapshot || snapshot->GetID()!=family)snapshot=learned;
    const int rune=snapshot->GetRuneSlot();const int first=family==1046?10460:10470;
    for(int id=first;id<=first+(family==1046?2:3);++id)
        while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);
    CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(first+rune);if(!data)return mrcFalse;
    const int ms=family==1046?(rune==2?10000:5000):(rune==1?15000:10000);
    const int stacks=family==1047?(rune==1?6:4):1;
    return owner->AppendAura(data,owner,owner->GetObjID(),snapshot->GetExParam(),CONVERT_TIME(ms),stacks,family,snapshot->GetLevel())?mrcTrue:mrcFalse;
}
bool BlocksSlow(CCharacter* target,CCharacter* caster,CAura* aura,const ExtraParam* params)
{
    if(!Ward(target) || !caster || caster==target || caster->GetObjType()!=otRole || !aura || aura->GetAttr(aatCategory)!=acNegative)return false;
    auto value=[&](const ModifierParam& p){return params && p.nXType>=1 && p.nXType<=4?params->m_nX[p.nXType-1]:p.nParam;};
    std::vector<int> pending{aura->GetAttr(aatOnAppend),aura->GetAttr(aatAfterStack)};std::set<int> visited;
    while(!pending.empty() && visited.size()<512)
    {
        const int id=pending.back();pending.pop_back();if(!id || !visited.insert(id).second)continue;
        ModifierNode* node=CModifierTree::GetInstance().GetGlobalNode(id);if(!node)continue;
        // Native speed is a movement interval: a positive A/B delta slows.
        if(node->nType==mttCharacter && (node->nKey==1 || node->nKey==2))
        {
            const int attr=value(node->Param[0]);
            if((attr==catWalkSpeed || attr==catRunSpeed) && value(node->Param[1])>0)return true;
        }
        pending.push_back(node->nTrueRetNode);pending.push_back(node->nFalseRetNode);pending.push_back(node->nNextNode);
    }
    return false;
}
void Incoming(CBullet* bullet)
{
    if(!bullet || bullet->GetEffectValue()<=0 || bullet->GetBulletType()!=betDamage)return;
    CCharacter* target=bullet->GetTarget();CCharacter* caster=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!target || !caster)return;
    const int type=bullet->GetSpellAttr(satAttackType);
    if(CAuraInstance* ward=Ward(target))
        if(type==spatMag || type==spatTao)
            bullet->SetEffectValue(bullet->GetEffectValue()*(RATE_MAX-g_Max(0,g_Min(10000,ward->GetExtraParam()->m_nX[3])))/RATE_MAX);
    if(type!=spatPhy && type!=spatStab && type!=spatArchery)return;
    if(bullet->GetSpellID()>=10470 && bullet->GetSpellID()<=10473)return; // Never reflect a reflection.
    CAuraInstance* bell=Bell(target);if(!bell || bell->GetStackCount()<=0)return;
    const int rune=bell->GetID()-10470,level=bell->GetSpellLevel();
    const ExtraParam params=*bell->GetExtraParam();
    // X1 is the authored physical block rate; X3 is explicitly interpreted
    // as the received-player-leech reduction. Snapshot survives the last soul.
    if(caster->GetObjType()==otRole)LeechRates()[bullet]=g_Max(0,g_Min(10000,10000+params.m_nX[2]));
    bullet->SetEffectValue(bullet->GetEffectValue()*g_Max<INT64>(0,RATE_MAX+params.m_nX[0])/RATE_MAX);
    target->ReduceAuraStack(bell,1);
    if(caster->GetObjType()==otRole && !caster->IsDead())
        if(CSpell* reflection=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(10470+rune,level,0))
            target->CastInstantSpell(target,reflection,caster,caster->GetX(),caster->GetY(),caster->GetZ());
}
int ScaleLeech(CBullet* bullet,int amount)
{
    if(amount<=0)return amount;const auto& rates=LeechRates();const auto found=rates.find(bullet);
    return found==rates.end()?amount:static_cast<int>(static_cast<INT64>(amount)*found->second/RATE_MAX);
}
void CapturePower(CBullet* bullet)
{
    if(!bullet || bullet->GetBulletType()!=betDamage || !SwordAttack(bullet->GetSpellID()))return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!Learned(owner,1132))return;
    if(CAuraInstance* boost=owner->GetFirstAura(11320))PowerBonuses()[bullet]=boost->GetExtraParam()->m_nX[1];
}
void BeforeDamage(CBullet* bullet)
{
    auto found=PowerBonuses().find(bullet);
    if(found!=PowerBonuses().end())bullet->SetX(bullet->GetX()+found->second);
}
int AttackDamage(CBullet* bullet)
{
    if(!bullet)return mrcFalse;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();if(!owner || !target)return mrcFalse;
    const ExtraParam& p=*bullet->GetSpellExParam();const int rune=bullet->GetSpellRuneSlot();
    if(bullet->GetSpellID()==1435)
    {
        const INT64 distance=g_Max(g_Abs(target->GetX()-owner->GetX()),g_Abs(target->GetY()-owner->GetY()))/GRID_WIDTH;
        const int coefficient=rune==1?(p.m_nX[3]?p.m_nX[1]:p.m_nX[0]):p.m_nX[g_Min<INT64>(2,g_Max<INT64>(0,distance-1))];
        bullet->SetX(bullet->GetX()*coefficient/RATE_MAX);return mrcTrue;
    }
    if(bullet->GetSpellID()!=1450)return mrcFalse;
    // Only aura TemplateIDs belong here. Guard Arrow 20523 is a spell,
    // and the current SpecialItem table has no aura 45904.
    const int magic[]={25350,25351,25352,30250,30252,30254,30256,30270,30276,45906};
    const int physical[]={10470,10471,10472,10473,20520,20521,20522,12090,12091,12092,12093,12130,12131,12132,12133};
    bool shield=false;
    for(int id:magic)shield=shield || target->GetFirstAura(id)!=nullptr;
    for(int id:physical)shield=shield || target->GetFirstAura(id)!=nullptr;
    int flat=p.m_nX[0],coefficient=p.m_nX[1];
    if(shield)
    {
        flat=p.m_nX[2];coefficient=(rune==1 || rune==2)?cqyh::class_skill::Extra(1450,bullet->GetSpellLevel(),rune,5):p.m_nX[3];
    }
    bullet->SetX(flat+bullet->GetX()*coefficient/RATE_MAX);
    // Only the named player shield family is breakable, never arbitrary
    // positive buffs, and never a guaranteed proc in the test fixture.
    if(target->GetObjType()==otRole && (rune==1 || rune==2) && g_Random(RATE_MAX)<p.m_nX[3])
    {
        if(rune==1)for(int id:magic)while(CAuraInstance* state=target->GetFirstAura(id))target->RemoveAura(state,TRUE);
        if(rune==2)for(int id:physical)while(CAuraInstance* state=target->GetFirstAura(id))target->RemoveAura(state,TRUE);
    }
    return mrcTrue;
}
void Resolved(CBullet* bullet)
{
    if(!bullet || bullet->GetBulletType()!=betDamage || !SwordAttack(bullet->GetSpellID()))return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CSpell* skill=Learned(owner,1132);if(!skill || owner->IsDead())return;
    if(PowerBonuses().count(bullet))
        if(CAuraInstance* boost=owner->GetFirstAura(11320))owner->RemoveAura(boost,TRUE);
    const UINT32 cooldown=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,1132);
    if(bullet->GetSpellID()!=1430 || bullet->GetTargetHpChangeValue()>=0 || !owner->GetCoolDown().CheckReady(cooldown))return;
    CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(11320);if(!data)return;
    if(owner->AppendAura(data,owner,owner->GetObjID(),skill->GetExParam(),CONVERT_TIME(3000),1,1132,skill->GetLevel()))
    {
        INT32 duration=CONVERT_TIME(g_Max(1000,skill->GetExParam()->m_nX[2]));owner->AddCooldown(cooldown,duration);
        if(CAura* cd=CSpellConfig::GetInstance().FindAuraTemplate(11321))owner->AppendAura(cd,owner,owner->GetObjID(),skill->GetExParam(),duration,1,1132,skill->GetLevel());
    }
}
void ChargeHit(CCharacter* owner,CCharacter* target)
{
    CSpell* skill=Learned(owner,1135);if(!skill || (target && target->IsDead()))return;
    CSpellInstance* cast=owner->GetPendingSpell();if(!cast || cast->GetID()!=1035)return;
    const UINT32 cooldown=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,1135);
    if(!owner->GetCoolDown().CheckReady(cooldown))return;
    CSpell* child=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(11350,skill->GetLevel(),0);if(!child)return;
    // A successful dash grants movement speed even on open ground.
    // Only a collision can deal damage. The shared cooldown prevents a second proc.
    if(target && owner->CastInstantSpell(owner,child,target,target->GetX(),target->GetY(),target->GetZ())!=errSuccess)return;
    INT32 duration=CONVERT_TIME(g_Max(1000,child->GetExParam()->m_nX[2]));owner->AddCooldown(cooldown,duration);
    if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(11350))owner->AppendAura(data,owner,owner->GetObjID(),child->GetExParam(),CONVERT_TIME(6000),1,1135,skill->GetLevel());
}
void ResetBullet(CBullet* bullet){LeechRates().erase(bullet);PowerBonuses().erase(bullet);}
}}

