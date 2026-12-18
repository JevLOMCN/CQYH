#pragma once

#include "role.h"
#include "spell_config.h"
#include "aura_instance.h"
#include "sorcerer_cond_switch_math.h"

namespace cqyh { namespace sorcerer {
inline CAuraInstance* FindDevour(CCharacter* character)
{
    for (int type = auetNone; type < auetTotal; ++type)
    {
        CAuraInstance* aura = character->GetAuraList().BeginAura(type);
        while ((aura = character->GetAuraList().NextAura(type, aura)) != nullptr)
            if (aura->GetID() >= 32150 && aura->GetID() <= 32153 && !aura->NeedRemove())
                return aura;
    }
    return nullptr;
}

// Explicit native reconstruction, not recovered original node arithmetic:
// X1/10000 maximumMP paid each second; X2 is the authored fixed cost(0);
// X3/10000 maximumHP healed only after payment. Native ChangeHp clamps at max.
inline void DevourTick(CAuraInstance* aura, CCharacter* character)
{
    if (character->IsDead() || character->GetHp() <= 0)
    {
        character->RemoveAura(aura,TRUE);
        return;
    }
    ExtraParam* param = aura->GetExtraParam();
    const int cost = DevourAmount(character->GetAttr(catMaxMp),param->m_nX[0],param->m_nX[1]);
    if (!CanPayDevour(character->GetMp(),cost,character->IsDead()))
    {
        character->RemoveAura(aura,TRUE);
        return;
    }
    const int heal = DevourAmount(character->GetAttr(catMaxHp),param->m_nX[2]);
    character->ChangeMp(-cost);
    aura->SetTotalEffectValue(heal);
    // Keep native aura119 effects/triggers and HP clamping, while bypassing
    // the unrelated generic HOT attack-scaling formula.
    aura->DoTimeupEffect(character,FALSE);
}

// No shared attribute/DB ABI extension: only the evidenced self statuses
// contribute to a Sorcerer's magic hit. Absence/zero preserves legacy rolls.
inline int InfusionMagicHit(CCharacter* character)
{
    if (!character || character->GetClass() != 6) return 0;
    int result = 0;
    for (int type = auetNone; type < auetTotal; ++type)
    {
        CAuraInstance* aura = character->GetAuraList().BeginAura(type);
        while ((aura = character->GetAuraList().NextAura(type, aura)) != nullptr)
        {
            const int id = aura->GetID();
            if (!aura->NeedRemove() && (id == 32130 || id == 32132 || id == 32134
                || id == 32135 || id == 32153))
                result += aura->GetEffectPct();
        }
    }
    return result > 10000 ? 10000 : (result > 0 ? result : 0);
}

constexpr bool IsInfusionRegeneration(int id)
{
    return id == 32131 || id == 32133 || id == 32136;
}

// Original Buff32131/33/36: a nine-second aura with a three-second
// recovery interval. Rune2 explicitly recovers three crystals immediately.
// Resolve the learned crystal spell's own rune/level/parameters: borrowing
// infusion's X2 would silently replace crystal healing with zero.
inline void RecoverInfusionCrystals(CCharacter* character, int count)
{
    if (!character || character->GetObjType() != otRole) return;
    CRole* role = static_cast<CRole*>(character);
    CSpell* crystal = role->GetSpellBook().GetMainSpell(3204);
    if (!crystal) return;
    const int auraID = crystal->GetRuneSlot() == 1 ? 32042 : 32041;
    CAuraTemplate* aura = CSpellConfig::GetInstance().FindAuraTemplate(auraID);
    if (!aura) return;
    for (int i = 0; i < count; ++i)
        character->AppendAura(aura, character, character->GetObjID(),
            crystal->GetExParam(), 0, 0, crystal->GetID(), crystal->GetLevel());
}
}}
