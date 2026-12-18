#include "stdafx.h"
#include "rogue_dart.h"
#include "character.h"
#include "spell_instance.h"
#include "spell_bullet.h"
#include "spell_config.h"
#include "game_world.h"
#include "target_scanner.h"

namespace cqyh { namespace rogue_dart {
namespace {
// Reserved inside a private spell instance, never uploaded by the client.
// The full live MDF was checked: no Char138/Bullet64 uses bit30.
const int RecallFlag=30;
CCharacter* RecallTarget(CCharacter* caster)
{
    if(!caster || caster->IsDead())return nullptr;
    CAuraInstance* mark=caster->GetFirstAura(15412);
    if(!mark || mark->NeedRemove())return nullptr;
    INT32 id=0;if(!mark->GetExtraData(0,id))return nullptr;
    CCharacter* target=CGameWorld::GetInstance().FindValidCharacter(id);
    return target && !target->IsDead() && target->GetScene()==caster->GetScene() && caster->CanAttack(target)?target:nullptr;
}
CAuraInstance* Add(CCharacter* target,CCharacter* caster,int id,ExtraParam* params,int rank,int duration,int root=1541)
{
    CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(id);
    return aura?target->AppendAura(aura,caster,caster->GetObjID(),params,CONVERT_TIME(duration),0,root,rank):nullptr;
}
}
CCharacter* GetRecallTarget(CCharacter* caster){return RecallTarget(caster);}
bool IsRecall(CSpellInstance* spell)
{
    return spell && (spell->GetID()==1541 || spell->GetID()==1934) && spell->GetRuneSlot()==1 && spell->GetFlagBits().CheckFlag(RecallFlag);
}
void PrepareRecall(CCharacter* caster,CSpellInstance* spell,CCharacter* target)
{
    if(!spell || (spell->GetID()!=1541 && spell->GetID()!=1934) || spell->GetRuneSlot()!=1 || !target || RecallTarget(caster)!=target)return;
    spell->GetFlagBits().SetFlag(RecallFlag);
    spell->SetAttr(satInitialCostValue,0);spell->SetAttr(satInitialCostValuePct,0);
    spell->SetAttr(satModifierCostValue,0);spell->SetAttr(satModifierCostValuePct,0);
    spell->SetAttr(satPrepareTimeMin,0);spell->SetAttr(satPrepareTimeMax,0);
    spell->SetAttr(satHardTime,125);spell->SetAttr(satCoolDownTriggerType,spcdtOnCast);
    // Keep skill1541 and the original serial. Only this owned instance changes;
    // the original throw's self/group cooldowns remain in the character book.
    for(int i=0;i<MAX_EX_CAST;++i){spell->GetData()->m_ExCastPoint[i].m_nExCastTime=0;spell->GetData()->m_ExCastPoint[i].m_nExOnCast=0;}
}
int OnHit(CBullet* bullet)
{
    if(!bullet || (bullet->GetSpellID()!=1541 && bullet->GetSpellID()!=1549) || bullet->GetEffectValue()<=0)return mrcFalse;
    CCharacter* caster=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    if(!caster || !target || target->IsDead())return mrcFalse;
    const int rune=bullet->GetSpellRuneSlot(),rank=bullet->GetSpellLevel();
    ExtraParam* params=bullet->GetSpellExParam();
    if(bullet->GetSpellID()==1549)
    {
        // Basic Dart carries no inscriptions. Its actual negative X3 is the
        // run-speed percentage, while X4 remains the direct damage flat.
        ExtraParam slow=*params;
        slow.m_nX[3]=static_cast<int>(static_cast<INT64>(target->GetAttr(catRunSpeed))*g_Max(0,-params->m_nX[2])/RATE_MAX);
        Add(target,caster,15410,&slow,rank,4000,1549);
        return mrcTrue;
    }
    Add(target,caster,rune==2?15414:15410,params,rank,4000);
    if(rune==1)
        if(CAuraInstance* mark=Add(caster,caster,15412,params,rank,4000))
            mark->SetExtraData(0,static_cast<INT32>(target->GetObjID()));
    return mrcTrue;
}
int OnCast(CCharacter* character,bool delayed)
{
    if(!character)return mrcFalse;
    if(!delayed)
    {
        CSpellInstance* spell=character->GetPendingSpell();
        if(!IsRecall(spell))return mrcTrue; // Ordinary throw continues at ExCast1.
        CCharacter* target=RecallTarget(character);
        if(!target)return mrcFalse;
        int direction=ConvertToDir8(g_GetDirection(target->GetX(),target->GetY(),character->GetX(),character->GetY()));
        const int offsets[]={0,1,-1,2,-2,3,-3,4};
        for(int offset:offsets)
        {
            const int dir=NormalizeDirection8(direction+offset);
            if(character->BlinkTo(target->GetX()+g_nAdjacentX[dir]*GRID_WIDTH,target->GetY()+g_nAdjacentY[dir]*GRID_WIDTH))
            {
                if(CAuraInstance* mark=character->GetFirstAura(15412))character->RemoveAura(mark,TRUE);
                return mrcTrue;
            }
        }
        return mrcFalse;
    }
    CAuraInstance* pending=character->GetPendingAura();
    if(!pending || character->IsDead())return mrcFalse;
    // Called on removal: expiry activates, early dispel/map cleanup does not.
    // GetRemainFrm is unsigned, so an expired frame wraps into the high half.
    const UINT32 remaining=pending->GetRemainFrm();
    if(remaining>0 && remaining<0x80000000u)return mrcFalse;
    CCharacter* caster=CGameWorld::GetInstance().FindValidCharacter(pending->GetCasterID());
    if(!caster || caster->GetScene()!=character->GetScene())return mrcFalse;
    ExtraParam slowParams=*pending->GetExtraParam();
    // Typed MDF parameters select X directly; their label is not an arithmetic
    // expression. Char_A speed takes ms, while the shipped X4 is a frame count.
    slowParams.m_nX[3]=(slowParams.m_nX[3]*1000+GAME_FPS-1)/GAME_FPS;
    Add(character,caster,15411,&slowParams,pending->GetSpellLevel(),6000);
    // Propagated15413 has its own non-spreading delay; it cannot fan out again.
    if(pending->GetID()==15414 && character->GetRegion())
    {
        CTargetScanner scanner;
        if(scanner.Init(caster,sprtGridRect,3,0,0,0,(1<<otRole)|(1<<otNpc),1<<sptrEnemy,7,FALSE,FALSE,TRUE,0))
        {
            scanner.SetCenterPt(character->GetX(),character->GetY(),character->GetZ());
            scanner.SetTargetPt(character->GetX(),character->GetY(),character->GetZ());
            if(scanner.Scan(character->GetRegion(),caster))
            {
                scanner.BeginTarget();int count=0;
                while(TARGET_NODE* node=scanner.NextTarget())
                {
                    CCharacter* target=CGameWorld::GetInstance().FindValidCharacter(node->dwTargetID);
                    if(!target || target==character || target->IsDead())continue;
                    Add(target,caster,15413,pending->GetExtraParam(),pending->GetSpellLevel(),5000);
                    if(++count>=8)break;
                }
            }
        }
    }
    return mrcTrue;
}
}}
