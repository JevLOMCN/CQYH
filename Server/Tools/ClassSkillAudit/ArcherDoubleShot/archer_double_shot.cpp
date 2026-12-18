#include "stdafx.h"
#include "archer_double_shot.h"
#include "double_shot_policy.h"
#include "character.h"
#include "role.h"
#include "spell_bullet.h"
#include "spell_instance.h"
#include "spell_config.h"
#include "game_world.h"
#include <map>
#include <vector>

namespace cqyh { namespace archer_double_shot {
#ifndef _ROBOT
namespace {
struct Shot
{
    UINT32 target;
    UINT32 due;
    const void* scene;
    int skill;
    int rank;
};
using Queue=std::map<UINT32,std::vector<Shot>>;
Queue& Pending(){static Queue pending;return pending;}
bool Archer(CCharacter* owner)
{
    return owner && owner->GetObjType()==otRole
        && static_cast<CRole*>(owner)->GetClass()==clsArcher;
}
}

bool TryQueue(CBullet* source,CSpell* child)
{
    if(!source || !child || !IsSecondArrow(source->GetSpellID(),child->GetID()))return false;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(source->GetCasterID());
    if(!Archer(owner))return false; // Preserve every unrelated native subspell.
    CCharacter* target=source->GetTarget();
    if(owner->IsDead() || !target || target->IsDead() || !owner->GetScene()
        || owner->GetScene()!=target->GetScene())return true;
    Pending()[owner->GetObjID()].push_back({target->GetObjID(),
        static_cast<UINT32>(CGameWorld::GetInstance().GetGameFrame())+DelayFrames,owner->GetScene(),
        child->GetID(),child->GetLevel()});
    return true;
}

void Tick(CCharacter* owner)
{
    if(!Archer(owner))return;
    auto it=Pending().find(owner->GetObjID());
    if(it==Pending().end())return;
    const UINT32 now=static_cast<UINT32>(CGameWorld::GetInstance().GetGameFrame());
    std::vector<Shot> due;
    auto& shots=it->second;
    for(auto shot=shots.begin();shot!=shots.end();)
    {
        if(owner->IsDead() || owner->GetScene()!=shot->scene)
            shot=shots.erase(shot);
        else if(Ready(now,shot->due))
        {due.push_back(*shot);shot=shots.erase(shot);}
        else ++shot;
    }
    if(shots.empty())Pending().erase(it);
    // Remove jobs before dispatch: reentrant native events cannot duplicate a shot.
    for(const Shot& shot:due)
    {
        CCharacter* target=CGameWorld::GetInstance().FindValidCharacter(shot.target);
        if(owner->IsDead() || !target || target->IsDead() || owner->GetScene()!=shot.scene
            || target->GetScene()!=owner->GetScene())continue;
        CSpell* spell=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(shot.skill,shot.rank,0);
        if(!spell)continue;
        // Native preparation + Cast notification + target-bearing real bullet.
        // Never add HP changes, fabricate a second hit, or replace an active cast.
        owner->CastInstantSpell(owner,spell,target,target->GetX(),target->GetY(),target->GetZ());
    }
}

void Cancel(CCharacter* owner)
{if(owner)Pending().erase(owner->GetObjID());}
#else
bool TryQueue(CBullet*,CSpell*){return false;}
void Tick(CCharacter*){}
void Cancel(CCharacter*){}
#endif
}}
