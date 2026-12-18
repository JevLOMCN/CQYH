#pragma once

#include <array>
#include "ws_f12_protect.h"
#include "ws_f12_protect_items.generated.h"

namespace cqyh::f12::swven {
// Internal GS command emitted after Gate has applied a validated Settings137 batch.
inline constexpr unsigned ApplySettings = 915;
inline constexpr unsigned kMissingHp = 0;
inline constexpr unsigned kRemainingMp = 1;
inline constexpr unsigned kRemainingHp = 2;
inline constexpr unsigned kAnyHpPotion = 1;
inline constexpr unsigned kAnyMpPotion = 2;

inline bool IsProtectionVariable(unsigned index) {
    return (index >= 90 && index <= 94) || (index >= 98 && index <= 101)
        || index == 122 || index == 126;
}

// AssistItem_classic: ItemType5/8 values keyed by Sort. The packed selectors
// for eight periodic rows have four bits, so never infer an item from other bits.
inline constexpr std::array<unsigned, 16> InstantBySort {
    0, 356, 357, 358, 351, 352, 353, 416, 417, 418, 411, 412, 413, 386, 387, 388
};
inline constexpr std::array<unsigned, 11> TeleportBySort {
    0, 80005, 80105, 80001, 80101, 80007, 80107, 80201, 80202, 80203, 80206
};

struct Configuration {
    std::array<BasicRule, 8> basic{};
    std::array<DamageRule, 2> damage{};
};

inline unsigned Teleport(unsigned sort) {
    return sort < TeleportBySort.size() ? TeleportBySort[sort] : 0;
}

template <typename Read> Configuration Decode(Read read) {
    Configuration result;
    const auto selectors = read(90);
    constexpr unsigned resource[] = {0, 1, 0, 1, 2, 1, 2, 1};
    for (unsigned i = 0; i < result.basic.size(); ++i) {
        const unsigned shift = i % 2 == 0 ? 16 : 0;
        const unsigned selector = (selectors >> (i * 4)) & 15u;
        auto& row = result.basic[i];
        row.resource = resource[i];
        row.threshold = (read(91 + i / 2) >> shift) & 0xffffu;
        row.intervalMs = (read(98 + i / 2) >> shift) & 0xffffu;
        row.item = i < 2 ? (selector == 1 ? i + 1 : 0)
            : i < 6 ? InstantBySort[selector] : Teleport(selector);
        row.enabled = row.item != 0 && (row.resource != kMissingHp || row.threshold != 0);
    }
    const unsigned damage[] = {read(122), read(126) >> 11};
    for (unsigned i = 0; i < result.damage.size(); ++i) {
        auto& row = result.damage[i];
        row.item = Teleport(damage[i] & 127u);
        row.threshold = (damage[i] >> 8) & 2047u;
        row.enabled = row.item != 0 && row.threshold != 0 && (damage[i] & 128u) != 0;
    }
    return result;
}

inline unsigned PairedInstant(unsigned item) {
    switch (item) {
    case 411: case 412: case 413: return item + 5;
    case 416: case 417: case 418: return item - 5;
    case 351: return 356;
    case 352: return 357;
    case 353: return 358;
    case 356: return 351;
    case 357: return 352;
    case 358: return 353;
    default: return 0;
    }
}

inline bool IsOrdinaryHpPotion(unsigned item) {
    switch (item) {
    case 301: case 302: case 303: case 306: case 307: case 308:
    // Direct UseItem recovery spells 4562..4564/4634..4635 only.
    // Scripted unpacking (including 392/393) is never automatic.
    case 311: case 312: case 391: case 394: case 395:
    case 396: case 397: case 398: case 399: case 400:
    case 331: case 610: case 611: case 612: case 613:
        return true;
    default: return false;
    }
}

inline bool IsOrdinaryMpPotion(unsigned item) {
    switch (item) {
    case 321: case 322: case 323: case 326: case 327: case 328:
    case 401: case 402: case 403: case 404: case 405:
    case 406: case 407: case 408: case 409: case 410:
    case 618: case 619: case 620: case 621:
        return true;
    default: return false;
    }
}

inline bool IsInstant(unsigned item) {
    return InstantProtectionItem(item) || (item >= 411 && item <= 413)
        || (item >= 416 && item <= 418);
}

// Prefer the selected template, then its bound/unbound twin, then
// an equivalent direct recovery stack in the same AssistItem group.
inline unsigned InstantGroup(unsigned item) {
    if (!IsInstant(item)) return 0;
    return item < 400 ? 1 + (item - 351) % 5 : 1 + (item - 411) % 5;
}

inline bool MatchesPotion(unsigned selected, unsigned item, bool paired) {
    if (selected == kAnyHpPotion) return !paired && IsOrdinaryHpPotion(item);
    if (selected == kAnyMpPotion) return !paired && IsOrdinaryMpPotion(item);
    if (!paired) return item && item == selected;
    return item != selected && InstantGroup(selected) && InstantGroup(selected) == InstantGroup(item);
}

inline bool Trigger(const BasicRule& rule, int hp, int maxHp, int mp, int maxMp) {
    if (rule.resource == kRemainingHp) {
        return rule.enabled && rule.item && hp > 0 && maxHp > hp
            && unsigned(hp) <= rule.threshold;
    }
    return TriggerBasic(rule, hp, maxHp, mp, maxMp);
}
}
