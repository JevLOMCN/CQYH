#pragma once
namespace cqyh { namespace mount {
// Actual authored active mount abilities. Never exempt the whole item-skill
// number range: it also contains ordinary consumable and combat abilities.
constexpr bool IsMountedActiveSkill(int id) { return id==45878 || id==45986; }
constexpr bool DoesNotRequireDismount(int id) { return id==4587 || IsMountedActiveSkill(id); }
} }
