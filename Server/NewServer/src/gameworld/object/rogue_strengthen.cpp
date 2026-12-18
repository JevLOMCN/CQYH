#include "stdafx.h"
#include "rogue_strengthen.h"
#include "rogue_combo.h"
#include "spell_bullet.h"
#include "game_world.h"
namespace cqyh { namespace rogue_strengthen {
namespace {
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
CAuraInstance* Add(CCharacter* target,CCharacter* owner,CSpell* skill,int id,int ms)
{
    CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(id);
    return data?target->AppendAura(data,owner,owner->GetObjID(),skill->GetExParam(),CONVERT_TIME(ms),0,skill->GetID(),skill->GetLevel()):nullptr;
}
}
int Stealth(CCharacter* owner)
{
    CSpell* skill=owner?cqyh::rogue::Learned(owner,1732):nullptr;
    if(!skill || owner->IsDead())return mrcFalse;
    Add(owner,owner,skill,17320,1000);
    if(g_Random(RATE_MAX)<skill->GetExParam()->m_nX[0])
    {
        for(int id=20440;id<=20443;++id)
            while(CAuraInstance* mark=owner->GetFirstAura(id))owner->RemoveAura(mark,TRUE);
        Add(owner,owner,skill,17321,3000);
    }
    return mrcTrue;
}
void AfterDefense(CBullet* bullet)
{
    if(!bullet)return;
    CCharacter* target=bullet->GetTarget();
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CSpell* skill=owner?cqyh::rogue::Learned(owner,1733):nullptr;
    if(!skill || !target || owner->IsDead())return;
    const UINT32 id=owner->GetObjID();
    const UINT32 cooldown=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,1733);
    if((Owned(target,15331,id) || Owned(target,15333,id) || Owned(target,15304,id)) && owner->GetCoolDown().CheckReady(cooldown))
        if(Add(target,owner,skill,17330,10000))
        {
            INT32 interval=CONVERT_TIME(5000);owner->AddCooldown(cooldown,interval);
            Add(target,owner,skill,17331,5000);Add(target,owner,skill,17332,1000);
        }
    if(CAuraInstance* mark=Owned(target,17330,id))
        bullet->SetEffectValue(bullet->GetEffectValue()*(RATE_MAX+g_Max(0,mark->GetExtraParam()->m_nX[0]))/RATE_MAX);
}
int RecoveryRate(CCharacter* target)
{
    int reduction=0;
    if(target)for(int type=auetNone;type<auetTotal;++type)
    {
        CAuraInstance* aura=target->GetAuraList().BeginAura(type);
        while((aura=target->GetAuraList().NextAura(type,aura))!=nullptr)
            if(!aura->NeedRemove() && aura->GetID()==17330)reduction=g_Max(reduction,aura->GetExtraParam()->m_nX[1]);
    }
    return RATE_MAX-g_Min(100,g_Max(0,reduction))*100;
}
}}
