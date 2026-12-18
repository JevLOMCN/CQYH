#pragma once

namespace cqyh { namespace sorcerer_summon {
// Reconstructed balance, not recovered retail modifier parameters. Chance is
// inherited from the reference server's explicitly labelled 20% test policy.
struct RunePolicy {
    int chance;
    int passiveIntervalMs;
    int lifetimeMs;
    int explosionGrids;
    int explosionTargets;
};
inline constexpr RunePolicy DefaultRunePolicy[4] = {
    {2000, 0, 30000, 0, 0},
    {10000, 10000, 30000, 0, 0},
    {2000, 0, 60000, 0, 0},
    {2000, 0, 30000, 3, 8},
};
inline bool ValidPolicy(const RunePolicy& p, int rune) {
    return rune >= 0 && rune < 4 && p.chance >= 0 && p.chance <= 10000 &&
        p.passiveIntervalMs >= 0 && p.passiveIntervalMs <= 3600000 &&
        p.lifetimeMs >= 1000 && p.lifetimeMs <= 3600000 &&
        (rune != 1 || (p.chance == 10000 && p.passiveIntervalMs >= 1000)) &&
        (rune != 3 || (p.explosionGrids >= 1 && p.explosionGrids <= 10 &&
                       p.explosionTargets >= 1 && p.explosionTargets <= 32));
}
inline bool PassiveAllowed(bool equipped, int count, int now, int ready,
                           int chance, int roll) {
    return equipped && count < 3 && now >= ready && chance > 0 &&
        chance <= 10000 && roll >= 0 && roll < chance;
}
} }
