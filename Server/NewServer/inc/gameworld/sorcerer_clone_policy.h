#pragma once
#include <cstdint>
namespace cqyh { namespace sorcerer_clone {
constexpr int Skill=3212;
constexpr bool ValidRune(int rune) { return rune>=0&&rune<=2; }
constexpr bool ValidParameters(int seconds,int damageDelta) {
    return seconds>0&&seconds<=3600&&damageDelta>=-10000&&damageDelta<=0;
}
constexpr int SnapshotDamageEnhance(int original,int damageDelta) {
    return static_cast<int>((10000LL+original)*(10000LL+damageDelta)/10000-10000);
}
} }
