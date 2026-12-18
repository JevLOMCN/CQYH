#include "stdafx.h"
#include "rogue_hunt.h"
#include "rogue_combo.h"
#include "spell_bullet.h"
#include "spell_instance.h"
#include "game_world.h"
#include <vector>

namespace cqyh { namespace rogue_hunt {
namespace {
const int Owners[]={15480,15400,15442,15430};
const int Targets[]={15487,15438,15448,15436};
const int Counters[]={15486,15404,15447,15435};
const int Steps[][4]={{15481,15482,15483,15484},{15401,15402,15403,0},{15443,15444,15445,15446},{15431,15432,15433,15434}};
CAuraInstance* Owned(CCharacter* target,int id,UINT32 owner)
{
    for(int type=auetNone;type<auetTotal;++type)
    {
        CAuraInstance* aura=target->GetAuraList().BeginAura(type);
        while((aura=target->GetAuraList().NextAura(type,aura))!=nullptr)
            if(!aura->NeedRemove() && aura->GetID()==id && aura->GetCasterID()==owner)return aura;
    }
    return nullptr;
}
void Remove(CCharacter* target,int id,UINT32 owner)
{
    if(id)while(CAuraInstance* aura=Owned(target,id,owner))target->RemoveAura(aura,TRUE);
}
void Add(CCharacter* target,CCharacter* owner,CSpell* skill,int id,int duration)
{
    if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(id))
        target->AppendAura(aura,owner,owner->GetObjID(),skill->GetExParam(),CONVERT_TIME(duration),0,1548,skill->GetLevel());
}
bool Eligible(CBullet* bullet)
{
    switch(bullet->GetSpellID())
    {
    case 1530:case 1541:case 1930:case 1931:case 1932:case 1933:return true;
    case 1537:return bullet->GetSpellRuneSlot()==1;
    default:return false;
    }
}
void Chase(CCharacter* owner,CSpell* skill,bool final)
{
    if(!final && owner->GetFirstAura(49163))return;
    for(int id:{49162,49163})
        if(CAuraInstance* aura=owner->GetFirstAura(id))owner->RemoveAura(aura,TRUE);
    if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(final?49163:49162))
    {
        ExtraParam params=*skill->GetExParam();params.m_nX[0]=final?-125:-63;
        owner->AppendAura(data,owner,owner->GetObjID(),&params,CONVERT_TIME(final?3000:1000),0,1548,skill->GetLevel());
    }
}
}
int OnCast(CCharacter* owner)
{
    CSpell* skill=owner?cqyh::rogue::Learned(owner,1548):nullptr;
    if(!skill || skill->GetRuneSlot()<0 || skill->GetRuneSlot()>3)return mrcFalse;
    CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(Owners[skill->GetRuneSlot()]);
    if(!data)return mrcFalse;
    // OnAttack reads the learned skill's original damage parameters. Only
    // this owner aura snapshot uses X1 for the explicit rank-scaled stat.
    ExtraParam params=*skill->GetExParam();params.m_nX[0]=skill->GetLevel()+1;
    return owner->AppendAura(data,owner,owner->GetObjID(),&params,CONVERT_TIME(10100),0,1548,skill->GetLevel())?mrcTrue:mrcFalse;
}
int OnAttack(CBullet* bullet,bool afterDamage)
{
    if(!bullet || !Eligible(bullet) || bullet->GetEffectValue()<=0)return mrcFalse;
    CCharacter* caster=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    if(!caster || !target || caster->IsDead())return mrcFalse;
    CSpell* skill=cqyh::rogue::Learned(caster,1548);
    if(!skill)return mrcFalse;
    const int rune=skill->GetRuneSlot();
    if(rune<0 || rune>3)return mrcFalse;
    const UINT32 owner=caster->GetObjID();
    if(!Owned(caster,Owners[rune],owner) || !Owned(target,Targets[rune],owner))return mrcFalse;
    CAuraInstance* counter=Owned(caster,Counters[rune],owner);
    const int count=counter?counter->GetStackCount():0;
    const int limit=rune==1?4:5;
    if(!afterDamage)
    {
        const ExtraParam& p=*skill->GetExParam();
        const INT64 damage=count+1>=limit
            ?bullet->GetEffectValue()*p.m_nX[3]/100+p.m_nX[2]
            :bullet->GetEffectValue()*(RATE_MAX+p.m_nX[0])/RATE_MAX+p.m_nX[1];
        bullet->SetEffectValue(damage);
        return mrcTrue;
    }
    for(int i=0;i<4;++i)Remove(target,Steps[rune][i],owner);
    if(rune==3)Chase(caster,skill,count+1>=limit);
    if(count+1>=limit)
    {
        // Clear ownership-specific marks only; another Assassin's declaration
        // and counters on the same enemy must survive this detonation.
        Remove(caster,Counters[rune],owner);Remove(caster,Owners[rune],owner);Remove(target,Targets[rune],owner);
        if(rune)
        {
            INT32 frames=-CONVERT_TIME(5000);
            caster->ChangeCooldown(MakeCoolDownID(COOLDOWN_SPELL,1548),frames);
            const SPELL_ENTRY* entry=skill->GetData();
            for(int i=0;i<entry->m_nCdGrpCount;++i)
                caster->ChangeCooldown(MakeCoolDownID(COOLDOWN_GROUP,entry->m_CdGrp[i].m_nCdGrpID),frames);
        }
        CSpell* visual=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(15480+rune,skill->GetLevel(),0);
        if(visual)caster->CastInstantSpell(caster,visual,target,target->GetX(),target->GetY(),target->GetZ());
    }
    else
    {
        Add(caster,caster,skill,Counters[rune],10100);
        Add(target,caster,skill,Steps[rune][count],10000);
    }
    return mrcTrue;
}
void TargetDied(CCharacter* target)
{
    if(!target)return;
    // Collect before removal: removing an aura also removes its event nodes
    // and must not invalidate the traversal collecting other owners' marks.
    struct Mark { int rune;UINT32 owner; };
    std::vector<Mark> marks;
    for(int type=auetNone;type<auetTotal;++type)
    {
        CAuraInstance* aura=target->GetAuraList().BeginAura(type);
        while((aura=target->GetAuraList().NextAura(type,aura))!=nullptr)
            for(int rune=0;rune<4;++rune)
                if(!aura->NeedRemove() && aura->GetID()==Targets[rune])marks.push_back({rune,aura->GetCasterID()});
    }
    for(const auto& mark:marks)
    {
        if(CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(mark.owner))
        {
            Remove(owner,Owners[mark.rune],mark.owner);
            Remove(owner,Counters[mark.rune],mark.owner);
        }
        Remove(target,Targets[mark.rune],mark.owner);
        for(int i=0;i<4;++i)Remove(target,Steps[mark.rune][i],mark.owner);
    }
}
}}
