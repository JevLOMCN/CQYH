#pragma once

#include "character.h"
#include "spell_config.h"
#include "spell_set.h"
#include "class_skill_monsters.h"

namespace cqyh { namespace rogue {
inline CSpell* Learned(CCharacter* owner, INT32 id)
{
    CSpellSet* set = owner->GetSpellBook().GetSpellSet(id);
    return set && set->GetLevel() >= 0 ? set->GetSpell() : nullptr;
}

inline bool Ready(CCharacter* owner, INT32 parent, INT32 auraID, bool guaranteed, CCharacter* victim = nullptr)
{
    CSpell* skill = Learned(owner, parent);
    if (!skill || owner->IsDead()) return false;
    if (owner->GetFirstAura(auraID)) return true;
    // Read the actual learned parent's current rank and inscription, rather
    // than the normal attack's level zero or the listener's root parameters.
    const bool blazing = parent == 1535 && skill->GetRuneSlot() == 4;
    INT32 chance=skill->GetExParam()->m_nX[0];
    if(parent==1531 && victim)
    {
        if(skill->GetRuneSlot()==3 && class_skill::HasMonsterFamily(victim,0,true))
            chance=skill->GetExParam()->m_nX[class_skill::NpcQuality(victim)>=6?3:2];
        else if(skill->GetRuneSlot()==4 && class_skill::HasMonsterFamily(victim,(1u<<3)|(1u<<5),true))
            chance=skill->GetExParam()->m_nX[2];
    }
    if (!guaranteed && !blazing && g_Random(RATE_MAX) >= chance) return false;
    CAura* aura = CSpellConfig::GetInstance().FindAuraTemplate(auraID);
    return aura && owner->AppendAura(aura, owner, owner->GetObjID(), skill->GetExParam(),
        0, 0, parent, skill->GetLevel()) != nullptr;
}
}}
