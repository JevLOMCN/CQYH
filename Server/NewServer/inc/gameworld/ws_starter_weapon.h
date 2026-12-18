#pragma once

class CRole;
namespace cqyh { namespace starter_weapon {
constexpr int Quest = 1443;
constexpr int Index = 1;
constexpr int Bit = 22;

// WS QuestTempID 1443, CheckClassVarCnt1..7. Spear roles created by
// earlier releases received 99900100 instead of the tutorial weapon.
constexpr int Expected(int cls) {
    constexpr int ids[] = {89900001,89900001,89900002,99900070,89900001,99900099,99900199};
    return cls >= 0 && cls < 7 ? ids[cls] : 0;
}
constexpr bool Matches(int cls, int item) {
    return (item != 0 && item == Expected(cls)) || (cls == 5 && item == 99900100);
}
constexpr int Progress(int original, bool worn) {
    return worn ? (original | (1 << Bit)) : (original & ~(1 << Bit));
}
bool Worn(CRole* role);
void Refresh(CRole* role, bool notify);
}}
