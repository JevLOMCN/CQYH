#pragma once
namespace cqyh { namespace sorcerer {
constexpr bool IsSoulPunctureDot(int aura) { return aura >= 32100 && aura <= 32103; }
// The original32100..32103 Buff assets explicitly set DotHoldOneHp.
constexpr int NonLethalTickDamage(int hp, int damage)
{
    return hp <= 1 || damage <= 0 ? 0 : (damage >= hp ? hp - 1 : damage);
}
}}
