#include "stdafx.h"
#include "rogue_kill.h"
#include "role.h"
#include "rogue_combo.h"
#include "class_skill_monsters.h"
#include "spell_bullet.h"
#include "game_world.h"
#include "rogue_strengthen.h"
namespace cqyh { namespace rogue_kill {
int DrugRecovery(CCharacter* owner,int amount,bool mana)
{
    if(!owner || amount<=0)return amount;
    int rate=RATE_MAX;
    if(owner->GetFirstAura(15312))rate+=RATE_MAX/2;
    if(!mana && owner->GetFirstAura(15353))rate/=2;
    rate=rate*cqyh::rogue_strengthen::RecoveryRate(owner)/RATE_MAX;
    return static_cast<int>((static_cast<INT64>(amount)*rate+RATE_MAX/2)/RATE_MAX);
}
void OnCombatHit(CBullet* bullet)
{
    if(!bullet || bullet->GetSpellID()!=1930 || bullet->GetEffectValue()<=0)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CSpell* crit=owner?cqyh::rogue::Learned(owner,1531):nullptr;
    if(!crit || owner->IsDead() || crit->GetRuneSlot()!=4 || g_Random(RATE_MAX)>=crit->GetExParam()->m_nX[3])return;
    if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(15312))
        owner->AppendAura(data,owner,owner->GetObjID(),crit->GetExParam(),CONVERT_TIME(10000),0,1531,crit->GetLevel());
}
int OnPrecisionHit(CBullet* bullet)
{
    if(!bullet || bullet->GetSpellID()!=1530 || bullet->GetEffectValue()<=0)return mrcFalse;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!owner || owner->IsDead())return mrcFalse;
    CSpell* skill=cqyh::rogue::Learned(owner,1534);
    if(!skill)return mrcFalse;
    const int rune=skill->GetRuneSlot();
    auto add=[&](int id,int ms)->CAuraInstance* {
        CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(id);
        return data?owner->AppendAura(data,owner,owner->GetObjID(),skill->GetExParam(),CONVERT_TIME(ms),0,1534,skill->GetLevel()):nullptr;
    };
    if(rune==4)
    {
        if(owner->GetFirstAura(15342) || g_Random(RATE_MAX)>=skill->GetExParam()->m_nX[1])return mrcFalse;
        CAuraInstance* stack=add(15341,10000);
        add(15344,1000);
        if(stack && stack->GetStackCount()>=5)
        {
            owner->RemoveAura(stack,TRUE);
            add(15342,6000+1000*skill->GetLevel());
        }
        return mrcTrue;
    }
    if(rune==5 && g_Random(RATE_MAX)<skill->GetExParam()->m_nX[1])
    {
        add(15345,6000);
        return mrcTrue;
    }
    return mrcFalse;
}
void OnLethalDamage(CBullet* bullet)
{
    if(!bullet)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* victim=bullet->GetTarget();
    if(!owner || owner->GetObjType()!=otRole || owner->IsDead() || !victim || !victim->IsDead() || victim->GetHp()>0)return;
    const bool wild=cqyh::class_skill::HasMonsterFamily(victim,0,true);
    const int id=bullet->GetSpellID();
    CSpell* crit=cqyh::rogue::Learned(owner,1531);
    if(wild && crit && crit->GetRuneSlot()==1 && (id==1530 || id==1930))
    {
        CSpell* burst=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(id==1530?15311:15312,crit->GetLevel(),0);
        if(burst)owner->CastInstantSpell(owner,burst,victim,victim->GetX(),victim->GetY(),victim->GetZ());
    }
    CSpell* scythe=cqyh::rogue::Learned(owner,1539);
    if(id!=1932 || !scythe || scythe->GetRuneSlot()!=1 || (!wild && victim->GetObjType()!=otRole))return;
    const UINT32 eventID=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,1539);
    if(!owner->GetCoolDown().CheckReady(eventID))return;
    if(wild && g_Random(RATE_MAX)>=scythe->GetExParam()->m_nX[2])return;
    INT32 interval=CONVERT_TIME(scythe->GetExParam()->m_nX[3]);
    owner->AddCooldown(eventID,interval);
    const int skills[]={1538,1537,1532};
    for(int skillID:skills)
    {
        if(wild && skillID!=1538)continue;
        CSpell* skill=cqyh::rogue::Learned(owner,skillID);
        if(!skill)continue;
        owner->ResetCooldown(MakeCoolDownID(COOLDOWN_SPELL,skillID));
        for(int i=0;i<skill->GetData()->m_nCdGrpCount;++i)
            owner->ResetCooldown(MakeCoolDownID(COOLDOWN_GROUP,skill->GetData()->m_CdGrp[i].m_nCdGrpID));
    }
}
void OnKill(CRole* owner,CCharacter* victim)
{
    if(!owner || owner->GetClass()!=clsRogue || owner->IsDead() || owner->GetHp()<=0)return;
    CSpell* blink=cqyh::rogue::Learned(owner,1537);
    if(victim && victim->GetScene()==owner->GetScene() && blink && blink->GetRuneSlot()==1
        && !owner->GetCoolDown().CheckReady(MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,1537)))
    {
        owner->ResetCooldown(MakeCoolDownID(COOLDOWN_SPELL,1537));
        for(int i=0;i<blink->GetData()->m_nCdGrpCount;++i)
            owner->ResetCooldown(MakeCoolDownID(COOLDOWN_GROUP,blink->GetData()->m_CdGrp[i].m_nCdGrpID));
    }
    CSpell* precision=cqyh::rogue::Learned(owner,1534);
    if(precision && precision->GetRuneSlot()==3 && cqyh::class_skill::HasMonsterFamily(victim,(1u<<2)|(1u<<4),true))
        owner->ChangeHp(static_cast<INT32>(precision->GetExParam()->m_nX[1]),cdrSpell);
}
}}
