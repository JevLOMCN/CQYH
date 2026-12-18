#pragma once
#include "ws_physical_cadence_policy.h"
#include "role.h"
#include "game_world.h"
#include "spell_config.h"
#include "spell_set.h"
#include "spell_instance.h"
#include <map>
#include "warrior_attack_trace.h"
namespace cqyh { namespace physical_cadence {
inline std::map<UINT32,Clock>& Clocks(){static std::map<UINT32,Clock> clocks;return clocks;}
inline void Forget(CRole* role){if(role)Clocks().erase(role->GetObjID());}
inline int Remaining(CRole* role){
    auto i=Clocks().find(role->GetObjID());
    return i==Clocks().end()?0:i->second.Remaining(role,CGameWorld::GetInstance().GetGameFrame());
}
inline bool Swing(CRole* role,int id){return Base(role->GetClass(),id)!=0;}
inline void Accepted(CCharacter* owner,CSpellInstance* actual){
    if(!owner||owner->GetObjType()!=otRole||!actual||!IsPhysicalSpellAttack(actual->GetAttr(satAttackType)))return;
    auto* role=static_cast<CRole*>(owner);const int baseID=Base(role->GetClass(),actual->GetID());if(!baseID)return;
    auto* known=role->GetSpellBook().GetSpellSet(baseID);if(!known)return;
    CSpell* base=CSpellConfig::GetInstance().FindSpellTemplate(baseID,known->GetLevel(),known->GetRuneSlot());
    if(!base)base=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(baseID,known->GetLevel(),0);
    if(!base)return;
    // Read the same base-attack timing inputs as ResetTimeParam + Hard. Do not
    // mutate learned templates, slow legitimate attack-speed buffs or count
    // each target/projectile of an intentional multi-hit as another swing.
    const int type=base->GetAttr(satAttackType);
    if(type<=spatInvalid||type>=spatTotal)return;
    int speed=base->GetAttr(satAffectedByAtkSpeed)?role->GetAttr(s_SpeedTable[type]):RATE_MAX;
    if(speed<=0)speed=RATE_MAX;
    const int weapon=base->GetAttr(satAffectedByWeaponSpeed)?g_GWConfig.BaseWeaponSpeed[role->GetWeaponType()]:RATE_MAX;
    auto scale=[&](int attr){return CONVERT_TIME((static_cast<INT64>(base->GetAttr(attr))*RATE_MAX/speed)*weapon/RATE_MAX);};
    const int reduction=g_Min(g_GWConfig.nHardParamA,g_Min(g_GWConfig.nHardParamB,role->GetLevel()*g_GWConfig.nHardParamC)+g_GWConfig.nHardParamD*role->GetAttr(catAtkSpeed));
    const int frames=Frames(scale(satPrepareTimeMin),scale(satHardTime),CONVERT_TIME(role->GetAttr(catExtraHardTime)),GAME_FPS,reduction,base->GetAttr(satHardTimeAffectedByCharLevel)!=0);
    Clocks()[role->GetObjID()].Accept(role,CGameWorld::GetInstance().GetGameFrame(),frames);
    cqyh::warrior_trace::Record(role,"accepted",actual->GetID(),actual->GetSpellSerial(),actual->GetScanner().GetLockedTarget(),frames,actual);
}
}}
