#pragma once
#include "role.h"
#include "item_bag.h"
#include "game_world.h"
#include "error_def.h"
#include "rogue_poison.h"

namespace cqyh { namespace rogue_instant {
inline bool Is(int id) { return id==1533 || id==1538 || id==1545 || id==1547; }
inline int Cast(CRole* role,CSpell* spell) {
    if(!role || !spell || role->GetClass()!=clsRogue || !Is(spell->GetID())
        || spell->GetAttr(satCastType)!=spctSwitch)return errSpellErrorType;
    if(!CGameWorld::GetInstance().CanCast())return errSpellDisabled;
    if(role->IsFreeMode())return errFreeMode;
    if(role->IsDead())return errSpellCastNoLive;
    if(role->GetState()!=rsPlaying || role->IsLoading())return errSpellConditionError;
    if(cqyh::rogue_poison::Restricted(role,spell)
        || (!spell->GetAttr(satCancelStiff) && role->GetStiffFlag().CheckFlag(cstfSilent)))return errSpellCastNoStiff;
    if(!role->GetFlag().FlagIncludeBits(spell->GetAttr(satCasterLimitBits)))return errSpellConditionError;
    if(!role->GetCCFlag().FlagNotIncludeBits(spell->GetAttr(satCasterCCLimitBits)))return errSpellCasterCCLimitBitsError;
    if(!(spell->GetAttr(satWeaponTypeR)&(1<<role->GetItemBag()->GetWeaponType())))return errSpellWeaponTypeError;
    // These four condition switches have MP costs but no item material cost.
    // Do not silently make a future material-bearing variant free.
    if(spell->GetAttr(satItemCostCount)>0)return errSpellLackOfItem;
    if(!spell->GetAttr(satCanCastOnMount) && role->GetFlag().CheckFlag(cfOnMount))role->OffMount();
    // Native switch path checks/charges initial MP and normal cooldowns. Its
    // stack-local instance does not replace the attack, cache or movement path.
    return role->CastInstantSpell(role,spell,role,role->GetX(),role->GetY(),role->GetZ());
}
}}
