#pragma once

namespace cqyh { namespace sorcerer {
// Only a smart-position missile's own object child may reuse the current
// client request target. Never borrow another spell's previous selection.
constexpr bool UseRequestTarget(int parent, int child)
{
    return (parent == 3201 && child >= 32010 && child <= 32016 && child % 2 == 0)
        || (parent == 3217 && child == 32170);
}
constexpr bool UseRequestTargetForSingleDamage(int spell)
{
    return spell == 3210 || spell == 3208;
}

// Left-click / continuous burst entries for 妖术弹 and 初级妖术弹.
constexpr bool IsMissileBurst(int spell)
{
    return spell == 3200 || spell == 3201 || spell == 3217;
}

// Client left-click usually sends 3200; upgrade like archer 2040→2041.
constexpr int ResolveLeftClickAttack(int classId, int spell, bool learned3201, bool learned3217, bool hasTarget = true)
{
    if (classId != 6 || spell != 3200 || !hasTarget)
        return spell;
    if (learned3201)
        return 3201;
    if (learned3217)
        return 3217;
    return 3200;
}

// Far / lost / illegal targets must stop continuous missile casting.
// Numeric values match Common/define/error_def.h spell target failures.
constexpr bool StopsMissileBurst(int err)
{
    return err == 1285   // errSpellNoTarget
        || err == 1303   // errSpellOutOfRange
        || (err >= 1295 && err <= 1301); // errSpellInValidTarget*
}
}}
