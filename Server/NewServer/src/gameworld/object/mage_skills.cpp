#include "stdafx.h"
#include "ws_dragon_effects.h"
#include "mage_skills.h"
#include "spell_bullet.h"
#include "game_world.h"
#include "role.h"
#include "spell_instance.h"
#include "spell_config.h"
#include "spell_set.h"
#include "aura_instance.h"
#include "missile.h"
#include "missile_data.h"
#include "class_skill_extra.h"
#include "npc.h"
#include "pet_data.h"
#include <algorithm>
#include <map>
#include <set>

namespace cqyh { namespace mage {
namespace {
struct ElementRate { int element,rate; UINT32 frame; int rune=0,rank=0; };
using CastKey=std::pair<UINT32,INT32>;
std::set<CSpellInstance*>& CommittedInstances()
{ static auto* seen=new std::set<CSpellInstance*>;return *seen; }
std::map<CastKey,ElementRate>& ElementRates()
{ static auto* rates=new std::map<CastKey,ElementRate>;return *rates; }

bool OrdinaryElementRoute(int rune,int element)
{
    // Reference all-rune routers retain ordinary effects on the other two elements.
    // Selected elements use rune snapshots; other elements retain the ordinary route.
    if(rune<0 || rune>3 || element<0 || element>2)return false;
    const int special[]={-1,0,2,1};
    return element!=special[rune];
}
std::map<CSpellInstance*,ElementRate>& ScopedSpellRates()
{ static auto* rates=new std::map<CSpellInstance*,ElementRate>;return *rates; }
std::map<CMissile*,ElementRate>& FieldRates()
{ static auto* rates=new std::map<CMissile*,ElementRate>;return *rates; }
std::map<CBullet*,ElementRate>& BulletRates()
{ static auto* rates=new std::map<CBullet*,ElementRate>;return *rates; }
const ElementRate* ResolveSpellRate(CSpellInstance* spell)
{
    if(!spell)return nullptr;
    auto scoped=ScopedSpellRates().find(spell);
    if(scoped!=ScopedSpellRates().end())return &scoped->second;
    auto root=ElementRates().find({spell->GetFromObjID(),spell->GetSpellSerial()});
    if(root==ElementRates().end() || CGameWorld::GetInstance().GetGameFrame()-root->second.frame>=CONVERT_TIME(20000))return nullptr;
    return &root->second;
}

int ElementRoot(int id)
{
    switch(id)
    {
    case 2531:case 2534:case 2539:case 2540:case 2544:case 2545:case 2549:return 0;
    case 2537:case 2550:return 1;
    case 2533:case 2536:case 2546:return 2;
    default:return -1;
    }
}
int ElementBullet(int id)
{
    switch(id)
    {
    case 2534:case 25311:case 25312:case 25340:case 2539:case 2540:case 2544:case 2545:
    case 25492:case 25491:case 25490:case 2549:
    case 25310:case 25313:case 25341:case 25342:return 0;
    case 2537:case 2550:case 25502:case 25504:return 1;
    case 2533:case 2536:case 25360:case 2546:case 25333:case 25335:case 25338:case 25339:return 2;
    default:return -1;
    }
}
bool Mage(CCharacter* owner)
{
    return owner && owner->GetObjType()==otRole && static_cast<CRole*>(owner)->GetClass()==clsMage;
}
bool State(CCharacter* owner,int id,ExtraParam params,int ms,int rank,int stacks=1,int source=2554)
{
    CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(id);
    return data && owner->AppendAura(data,owner,owner->GetObjID(),&params,CONVERT_TIME(ms),stacks,source,rank);
}

void PetStrengthen(CBullet* bullet)
{
    if(!bullet || bullet->GetBulletType()!=betDamage)return;
    CCharacter* actor=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    if(!actor || actor->GetObjType()!=otNpc || !target)return;
    CNpc* pet=static_cast<CNpc*>(actor);
    const PET_DATA* petData=GetPetData(pet->GetPetType(),pet->GetPetInitLevel());
    if(!pet->IsPet() || !petData || petData->nBornType!=petBornByMage)return;
    CRole* owner=CGameWorld::GetInstance().FindValidRole(pet->GetHostID());
    if(!Mage(owner) || owner->IsDead())return;
    CSpellSet* set=owner->GetSpellBook().GetSpellSet(2741);
    // Learned passive: normal WS has no passive-slot equip request.
    if(!set || set->GetLevel()<0)return;
    CSpell* passive=set->GetSpell();if(!passive)return;
    int count=0;bool registered=false;
    for(int i=0;i<std::clamp(owner->GetPetCount(),0,owner->GetMaxPetCount());++i)
    {
        CNpc* other=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
        if(!other || other->IsDead() || !other->IsPet() || other->GetHostID()!=owner->GetObjID()
           || other->GetScene()!=owner->GetScene())continue;
        const PET_DATA* otherData=GetPetData(other->GetPetType(),other->GetPetInitLevel());
        if(!otherData || otherData->nBornType!=petBornByMage)continue;
        ++count;if(other==pet)registered=true;
    }
    if(count<3 || !registered)return;
    // Native shipped X1/X2 have no unit label. Reconstruct them explicitly as
    // pre-defense flat points: reduced player amountX1, ordinary targetX2.
    const int value=passive->GetExParam()->m_nX[target->GetObjType()==otRole?0:1];
    bullet->SetX(bullet->GetX()+(std::max)(0,value));
}
}

FieldSpellScope::~FieldSpellScope()
{
    if(m_spell)ScopedSpellRates().erase(m_spell);
}
void FieldSpellScope::Bind(CSpellInstance* spell,CSceneObject* source)
{
    if(m_spell)ScopedSpellRates().erase(m_spell);
    m_spell=nullptr;
    if(!spell || !source)return;
    if(source->GetObjType()==otMissile)
    {
        auto field=FieldRates().find(static_cast<CMissile*>(source));
        if(field==FieldRates().end())return;
        ScopedSpellRates()[spell]=field->second;m_spell=spell;
    }
    else if(source->GetObjType()==otRole || source->GetObjType()==otNpc)
    {
        CSpellInstance* parent=static_cast<CCharacter*>(source)->GetPendingSpell();
        auto scoped=ScopedSpellRates().find(parent);
        if(scoped==ScopedSpellRates().end())return;
        ScopedSpellRates()[spell]=scoped->second;m_spell=spell;
    }
}
void CaptureField(CMissile* field,CSpellInstance* spell)
{
    if(!field)return;
    FieldRates().erase(field);
    if(!spell || (ElementRoot(spell->GetID())<0 && ElementBullet(spell->GetID())<0))return;
    if(const ElementRate* rate=ResolveSpellRate(spell))FieldRates()[field]=*rate;
}
void ResetField(CMissile* field){FieldRates().erase(field);}
void CaptureBullet(CBullet* bullet,CSpellInstance* spell)
{
    if(!bullet || ElementBullet(bullet->GetSpellID())<0)return;
    if(const ElementRate* rate=ResolveSpellRate(spell))
        if(rate->element==ElementBullet(bullet->GetSpellID()))BulletRates()[bullet]=*rate;
}
void CaptureBullet(CBullet* bullet,CMissile* field)
{
    if(!bullet || ElementBullet(bullet->GetSpellID())<0)return;
    auto found=FieldRates().find(field);
    if(found!=FieldRates().end() && found->second.element==ElementBullet(bullet->GetSpellID()))
        BulletRates()[bullet]=found->second;
}
void ResetBullet(CBullet* bullet){BulletRates().erase(bullet);}

void Committed(CCharacter* owner,CSpellInstance* spell)
{
    // Native ExCast can precede DoEffect (Ice563ms < prepare625ms).
    // Publish before the first real effect; DoEffect remains a fallback.
    if(!Mage(owner) || !spell || spell->GetFromObjID()!=owner->GetObjID() || ElementRoot(spell->GetID())<0)return;
    if(!CommittedInstances().insert(spell).second)return;
    const UINT32 now=CGameWorld::GetInstance().GetGameFrame();
    auto& rates=ElementRates();
    for(auto it=rates.begin();it!=rates.end();)
        if(now-it->second.frame>=CONVERT_TIME(20000))it=rates.erase(it);else ++it;
    if(!Mage(owner) || !spell)return;
    const int element=ElementRoot(spell->GetID());if(element<0)return;
    CSpellSet* set=owner->GetSpellBook().GetSpellSet(2558);
    // Learned passive: normal WS has no passive-slot equip request.
    if(!set || set->GetLevel()<0)return;
    CSpell* passive=set->GetSpell();
    if(!passive || passive->GetRuneSlot()<0 || passive->GetRuneSlot()>3)return;
    const bool ordinary=OrdinaryElementRoute(passive->GetRuneSlot(),element);
    const int activeRune=ordinary?0:passive->GetRuneSlot();
    const int counters[]={25580,25582,25581};
    const int visuals[][3]={{25583,25584,25585},{25586,25587,25588},{25589,25510,25511},
                            {25512,25513,25514},{25515,25516,25517},{25518,25519,25520}};
    const int visualGroup=ordinary?element:element+3;
    for(int id:counters)if(!CSpellConfig::GetInstance().FindAuraTemplate(id))return;
    for(const auto& group:visuals)for(int id:group)if(!CSpellConfig::GetInstance().FindAuraTemplate(id))return;
    int count=0;
    if(CAuraInstance* old=owner->GetFirstAura(counters[element]))count=old->GetStackCount();
    for(int id:counters)while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);
    for(const auto& group:visuals)for(int id:group)
        while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);

    ExtraParam params={};
    if(count>=3)
    {
        cqyh::dragon::ElementTriggered(owner);
        rates[{owner->GetObjID(),spell->GetSpellSerial()}]={element,std::clamp(passive->GetExParam()->m_nX[0],10000,100000),now,activeRune,passive->GetLevel()};
        if(activeRune==2)
        {
            ExtraParam boost={};boost.m_nX[0]=10;
            // Snapshot native Char1 adds max-magic, with ordinary expiry rollback.
            State(owner,25525,boost,10000,passive->GetLevel(),1,2558);
        }
        return;
    }
    ++count;
    State(owner,counters[element],params,20000,passive->GetLevel(),count,2558);
    State(owner,visuals[visualGroup][count-1],params,20000,passive->GetLevel(),1,2558);
}
void ResetSpell(CSpellInstance* spell)
{
    if(spell)CommittedInstances().erase(spell);
}

void Prepare(CCharacter* owner,CSpellInstance* spell)
{
    // Init is also the pool/stack-address reuse boundary for every class.
    if(spell)CommittedInstances().erase(spell);
    if(!Mage(owner) || !spell || spell->GetID()!=2554)return;
    CAuraInstance* overload=owner->GetFirstAura(25540);
    const int count=overload?std::clamp(overload->GetStackCount(),0,5):0;
    const INT64 value=static_cast<INT64>(spell->GetAttr(satInitialCostValue))*(1<<count);
    spell->SetAttr(satInitialCostValue,static_cast<INT32>(std::clamp<INT64>(value,0,0x7fffffff)));
}
int OnCast(CCharacter* owner,int family,int phase)
{
    if(!Mage(owner) || owner->IsDead())return mrcFalse;
    CSpellInstance* spell=owner->GetPendingSpell();
    if(!spell || spell->GetID()!=family)return mrcFalse;
    if(family==2559)
    {
        if(phase!=1)return mrcFalse;
        const int rune=spell->GetRuneSlot();
        if(rune<0 || rune>3)return mrcFalse;
        int element=rune-1;
        if(!rune)
        {
            // Reference A00: 50% fire/ice, otherwise50% fire/lightning,
            // otherwise ice/lightning. Exact probabilities3/8,3/8,1/4.
            const int roll=g_Random(0,8);element=roll<3?0:roll<6?1:2;
        }
        CSpell* data=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(25590+element,spell->GetLevel(),0);
        const MISSILE_DATA* fieldData=CDataManager<MISSILE_DATA>::GetInstance().GetData(25590+element+(rune?3:0));
        if(!data || !fieldData)return mrcFalse;
        CSpellInstance snapshot;
        if(!snapshot.Init(data,owner,owner->GetObjID(),CGameWorld::GetInstance().GetGameFrame(),owner->GetX(),owner->GetY(),owner->GetZ()))return mrcFalse;
        snapshot.SetIDLevelRune(25590+element,spell->GetLevel(),rune);
        if(rune)for(int i=0;i<4;++i)snapshot.SetX(i,spell->GetExParam()->m_nX[i]);
        CMissile* field=CGameWorld::GetInstance().NewMissile();
        if(!field)return mrcFalse;
        return field->Init(fieldData,owner,&snapshot,spell->GetScanner().GetTargetX(),spell->GetScanner().GetTargetY(),
                           spell->GetScanner().GetTargetZ(),owner->GetFaceDirection(),0)?mrcTrue:mrcFalse;
    }
    if(family==2557)
    {
        const int rank=std::clamp(spell->GetLevel(),0,3),rune=spell->GetRuneSlot();
        if(rune<0 || rune>3 || phase!=1)return mrcFalse;
        const int id=25571+rune;
        if(!CSpellConfig::GetInstance().FindAuraTemplate(id))return mrcFalse;
        ExtraParam params={};
        params.m_nX[0]=(rune==1?16:9)+2*rank;
        // Actual WS describes CURRENT MP. Capture once; later MP/equipment
        // changes cannot alter the amount subtracted by native aura rollback.
        params.m_nX[1]=static_cast<INT32>(static_cast<INT64>(owner->GetMp())*((rune==2?16:10)+2*rank)/100);
        const int duration=std::clamp(spell->GetExParam()->m_nX[2],1000,60000);
        for(int oldID=25571;oldID<=25574;++oldID)
            while(CAuraInstance* old=owner->GetFirstAura(oldID))owner->RemoveAura(old,TRUE);
        return State(owner,id,params,duration,rank,1,2557)?mrcTrue:mrcFalse;
    }
    if(family==2554)
    {
        const INT64 x=spell->GetScanner().GetTargetX(),y=spell->GetScanner().GetTargetY();
        if(g_Abs(x/GRID_WIDTH-owner->GetX()/GRID_WIDTH)>5 || g_Abs(y/GRID_WIDTH-owner->GetY()/GRID_WIDTH)>5)
            return mrcFalse;
        if(phase==0)return mrcTrue;
        if(phase!=1 || !CSpellConfig::GetInstance().FindAuraTemplate(25540) || !owner->BlinkTo(x,y))return mrcFalse;
        int count=1;
        if(CAuraInstance* old=owner->GetFirstAura(25540))
        { count=(std::min)(5,old->GetStackCount()+1);owner->RemoveAura(old,TRUE); }
        ExtraParam params={};
        if(!State(owner,25540,params,30000,spell->GetLevel(),count))return mrcFalse;
        if(spell->GetRuneSlot()==1)
        {
            int stacks=1;
            if(CAuraInstance* old=owner->GetFirstAura(25541))
            { stacks=(std::min)(5,old->GetStackCount()+1);owner->RemoveAura(old,TRUE); }
            params.m_nX[0]=(std::max)(0,spell->GetExParam()->m_nX[1])*stacks;
            if(!State(owner,25541,params,5000,spell->GetLevel(),stacks))return mrcFalse;
        }
        if(spell->GetRuneSlot()==2)
        {
            bool protectedNow=false;
            for(int id=25350;id<=25356;++id)protectedNow=protectedNow || owner->GetFirstAura(id);
            CSpellSet* learned=owner->GetSpellBook().GetSpellSet(2535);
            if(!protectedNow && learned && learned->GetLevel()>=0 && learned->GetSpell())
            {
                CSpellInstance shield;
                if(shield.Init(learned->GetSpell(),owner,owner->GetObjID(),CGameWorld::GetInstance().GetGameFrame(),owner->GetX(),owner->GetY(),owner->GetZ()))
                    owner->ApplyModifierTree(shield.GetData()->m_ExCastPoint[0].m_nExOnCast,&shield);
            }
        }
        return mrcTrue;
    }
    return mrcFalse;
}
void BeforeDamage(CBullet* bullet)
{
    if (!bullet)
        return;
    PetStrengthen(bullet);
    CCharacter* caster = CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if (!caster || caster->GetObjType() != otRole || static_cast<CRole*>(caster)->GetClass() != clsMage)
        return;
    if(bullet->GetSpellID()==2553)
    {
        const INT32 phase = bullet->GetEffectSerial();
        if (phase == 1 || phase == 2)bullet->SetX(bullet->GetX() / 3);
    }
    if(bullet->GetSpellID()>=25590 && bullet->GetSpellID()<=25592)
    {
        CCharacter* target=bullet->GetTarget();
        if(target && target->GetObjType()==otRole)
        {
            const ExtraParam& p=*bullet->GetSpellExParam();
            // Player and monster flat/coefficient are separate authored slots.
            const INT64 attack=std::max<INT64>(0,bullet->GetX()-p.m_nX[0]);
            bullet->SetX(p.m_nX[2]+(p.m_nX[1]>0?attack*p.m_nX[3]/p.m_nX[1]:0));
            if(target->GetFirstAura(25590))
                bullet->SetX(bullet->GetX()*(8000-1000*std::clamp(bullet->GetSpellLevel(),0,3))/RATE_MAX);
        }
    }
    auto it=BulletRates().find(bullet);
    if(it!=BulletRates().end() && ElementBullet(bullet->GetSpellID())==it->second.element)
        bullet->SetX(bullet->GetX()*it->second.rate/RATE_MAX);
}

void ResolveElementRune(CBullet* bullet)
{
    if(!bullet || bullet->GetTargetHpChangeValue()>=0)return;
    auto found=BulletRates().find(bullet);
    if(found==BulletRates().end())return;
    const auto rate=found->second;
    if(rate.rune!=1 && rate.rune!=3)return;
    if(ElementBullet(bullet->GetSpellID())!=rate.element)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    if(!Mage(owner) || !target || target->IsDead())return;
    const int id=rate.rune==1?25521:25533;
    ExtraParam params={};
    // Fire reference rank base6/9/12/15; client schedule first2s, then2s,10s.
    // Ice slow magnitude3nativeframes is a disclosed reconstruction (188ms).
    params.m_nX[0]=rate.rune==1?6+3*std::clamp(rate.rank,0,3):188;
    if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(id))
        target->AppendAura(aura,owner,owner->GetObjID(),&params,
                           CONVERT_TIME(rate.rune==1?10000:1500),1,2558,rate.rank);
}

void Resolved(CBullet* bullet)
{
    ResolveElementRune(bullet);
    if(!bullet || bullet->GetSpellID()<25590 || bullet->GetSpellID()>25592 || bullet->GetTargetHpChangeValue()>=0)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();if(!Mage(owner) || !target || target->IsDead())return;
    ExtraParam params={};
    if(target->GetObjType()==otRole)
        if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(25590))
            target->AppendAura(aura,owner,owner->GetObjID(),&params,CONVERT_TIME(2000),1,2559,bullet->GetSpellLevel());
    if(g_Random(0,10000)>=5000)return;
    const int element=bullet->GetSpellID()-25590,rune=bullet->GetSpellRuneSlot(),rank=bullet->GetSpellLevel();
    const int source=rune?2559:bullet->GetSpellID();
    const int value=cqyh::class_skill::Extra(source,rank,rune,5);
    const int extra=cqyh::class_skill::Extra(source,rank,rune,6);
    const int duration=element==0?std::clamp(extra,1,60)*1000:std::clamp(value,1,60)*1000;
    params.m_nX[0]=element==0?(std::max)(0,value):extra;
    if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(25593+element))
        target->AppendAura(aura,owner,owner->GetObjID(),&params,CONVERT_TIME(duration),1,2559,rank);
}
}}
