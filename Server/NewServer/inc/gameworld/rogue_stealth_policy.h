#ifndef CQYH_ROGUE_STEALTH_POLICY_H
#define CQYH_ROGUE_STEALTH_POLICY_H

namespace cqyh { namespace rogue {
template<class Character>
void BreakStealth(Character* character)
{
    if (!character) return;
    const int stealthAuras[] = {15320, 15321, 15323, 15325};
    for (int id : stealthAuras)
        while (auto* aura = character->GetFirstAura(id))
            character->RemoveAura(aura, true);
}
}}
#endif
