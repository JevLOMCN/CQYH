#include "sorcerer_summon_policy.h"
#include <cstdio>

int main() {
    using namespace cqyh::sorcerer_summon;
    int failures = 0;
    auto check = [&](bool ok) { if (!ok) ++failures; };
    for (int rune = 0; rune < 4; ++rune) {
        const auto p = DefaultRunePolicy[rune];
        check(ValidPolicy(p, rune));
        int accepted = 0;
        for (int roll = 0; roll < 10000; ++roll) {
            accepted += PassiveAllowed(true, 2, 160, 160, p.chance, roll);
            check(!PassiveAllowed(false, 0, 160, 160, p.chance, roll));
            check(!PassiveAllowed(true, 3, 160, 160, p.chance, roll));
            check(!PassiveAllowed(true, 2, 159, 160, p.chance, roll));
        }
        check(accepted == p.chance);
        auto bad = p; bad.lifetimeMs = 0; check(!ValidPolicy(bad, rune));
        bad = p; bad.chance = 10001; check(!ValidPolicy(bad, rune));
        check(!PassiveAllowed(true, 0, 160, 0, p.chance, -1));
    }
    check(DefaultRunePolicy[1].chance == 10000);
    check(DefaultRunePolicy[2].lifetimeMs > DefaultRunePolicy[0].lifetimeMs);
    auto bad = DefaultRunePolicy[1]; bad.passiveIntervalMs = 0; check(!ValidPolicy(bad, 1));
    bad = DefaultRunePolicy[3]; bad.explosionTargets = 33; check(!ValidPolicy(bad, 3));
    bad = DefaultRunePolicy[3]; bad.explosionGrids = 0; check(!ValidPolicy(bad, 3));
    std::printf("Summon admission/configuration: %d failures\n", failures);
    return failures ? 1 : 0;
}
