#include "stdafx.h"
#include "rogue_cold.h"
#include "rogue_combo.h"
#include "spell_instance.h"
#include "game_world.h"
namespace cqyh { namespace rogue_cold {
namespace {
void Add(CCharacter* target,CCharacter* owner,CSpell* skill,int id,int ms)
{
    if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(id))
    {
        ExtraParam params=*skill->GetExParam();
        if(id==15381)params.m_nX[1]=skill->GetRuneSlot()==3?-188:0;
        target->AppendAura(data,owner,owner->GetObjID(),&params,CONVERT_TIME(ms),0,1538,skill->GetLevel());
    }
}
}
void Prepare(CCharacter* owner,CSpellInstance* spell,CCharacter* target)
{
    if(!owner || !spell || !target || spell->GetID()!=1930 || !owner->GetFirstAura(15380) || !owner->GetFirstAura(15382))return;
    // C# Cold-triggered1930 accepts three grids; regular Critical remains
    // at its native melee range. Only this cast's scanner is extended.
    spell->SetAttr(satMaxGrids,3);spell->SetAttr(satMaxDistance,384);
}
int OnCast(CCharacter* owner,bool critical)
{
    CSpell* cold=owner?cqyh::rogue::Learned(owner,1538):nullptr;
    if(!cold || owner->IsDead())return mrcFalse;
    const int rune=cold->GetRuneSlot();
    if(!critical)
    {
        if(rune<=1)Add(owner,owner,cold,15382,15000);
        else if(rune==2)Add(owner,owner,cold,15381,15000);
        else if(rune==3)Add(owner,owner,cold,15381,3000);
        return mrcTrue;
    }
    CAuraInstance* ready=owner->GetFirstAura(15382);
    CSpellInstance* cast=owner->GetPendingSpell();
    if(!ready || !cast || !owner->GetFirstAura(15380))return mrcFalse;
    CCharacter* target=CGameWorld::GetInstance().FindValidCharacter(cast->GetScanner().GetLockedTarget());
    if(!target || target->IsDead() || target->GetScene()!=owner->GetScene())return mrcFalse;
    if(g_Max(g_Abs(target->GetX()-owner->GetX()),g_Abs(target->GetY()-owner->GetY()))>GRID_WIDTH)
    {
        const int direction=ConvertToDir8(g_GetDirection(target->GetX(),target->GetY(),owner->GetX(),owner->GetY()));
        if(!owner->Dash(3,target->GetX()+g_nAdjacentX[direction]*GRID_WIDTH,target->GetY()+g_nAdjacentY[direction]*GRID_WIDTH))return mrcFalse;
        Add(owner,owner,cold,15386,2000);
    }
    owner->RemoveAura(ready,TRUE);
    return mrcTrue;
}
void OnHit(CBullet* bullet)
{
    if(!bullet)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    CSpell* cold=owner?cqyh::rogue::Learned(owner,1538):nullptr;
    if(!cold || !target || owner->IsDead())return;
    CAuraInstance* state=owner->GetFirstAura(15381);
    if(!state || state->GetCasterID()!=owner->GetObjID())return;
    if(cold->GetRuneSlot()==2 && bullet->GetSpellID()==1930)
    {
        Add(target,owner,cold,15331,static_cast<int>(cold->GetExParam()->m_nX[0]));
        owner->RemoveAura(state,TRUE);
    }
    else if(cold->GetRuneSlot()==3 && target->GetObjType()==otRole && bullet->GetEffectValue()>0)
    {
        const UINT32 remaining=state->GetRemainFrm();
        if(remaining>0 && remaining<0x80000000u)
            state->ResetFrm(g_Min(static_cast<INT32>(remaining)+CONVERT_TIME(1000),CONVERT_TIME(3000)),0,TRUE);
    }
}
}}
