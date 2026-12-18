#include "../../Common/define/aura_def.h"
#include "../../Common/fusion/inc/spell_variable_columns.h"
#include "../../NewServer/inc/gameworld/sorcerer_spell_policy.h"
#include "../../NewServer/inc/gameworld/sorcerer_aura_policy.h"
static_assert(auetType24 == 24 && auetType39 == 39 && auetType50 == 50);
static_assert(auetType51 == 51 && auetType52 == 52 && auetType53 == 53 && auetTotal == 54);
static_assert(cqyh::sorcerer::UseRequestTarget(3201,32010));
static_assert(cqyh::sorcerer::UseRequestTarget(3201,32012));
static_assert(cqyh::sorcerer::UseRequestTarget(3201,32014));
static_assert(cqyh::sorcerer::UseRequestTarget(3201,32016));
static_assert(cqyh::sorcerer::UseRequestTarget(3217,32170));
static_assert(!cqyh::sorcerer::UseRequestTarget(3201,32011));
static_assert(!cqyh::sorcerer::UseRequestTarget(3201,32170));
static_assert(!cqyh::sorcerer::UseRequestTarget(3202,32010));
static_assert(!cqyh::sorcerer::UseRequestTarget(3217,32010));
static_assert(cqyh::sorcerer::UseRequestTargetForSingleDamage(3210));
static_assert(cqyh::sorcerer::UseRequestTargetForSingleDamage(3208));
static_assert(cqyh::sorcerer::IsMissileBurst(3200));
static_assert(cqyh::sorcerer::IsMissileBurst(3201));
static_assert(cqyh::sorcerer::IsMissileBurst(3217));
static_assert(!cqyh::sorcerer::IsMissileBurst(3202));
static_assert(cqyh::sorcerer::ResolveLeftClickAttack(6,3200,true,false)==3201);
static_assert(cqyh::sorcerer::ResolveLeftClickAttack(6,3200,false,true)==3217);
static_assert(cqyh::sorcerer::ResolveLeftClickAttack(6,3200,false,false)==3200);
static_assert(cqyh::sorcerer::ResolveLeftClickAttack(1,3200,true,true)==3200);
static_assert(cqyh::sorcerer::StopsMissileBurst(1285));
static_assert(cqyh::sorcerer::StopsMissileBurst(1303));
static_assert(cqyh::sorcerer::StopsMissileBurst(1297));
static_assert(!cqyh::sorcerer::StopsMissileBurst(1281));
static_assert(cqyh::sorcerer::NonLethalTickDamage(1,20)==0);
static_assert(cqyh::sorcerer::NonLethalTickDamage(10,20)==9);
static_assert(cqyh::sorcerer::NonLethalTickDamage(10,3)==3);
static_assert(cqyh::sorcerer::NonLethalTickDamage(10,-3)==0);
static_assert(!cqyh::sorcerer::UseRequestTargetForSingleDamage(3200));
static_assert(!cqyh::sorcerer::UseRequestTargetForSingleDamage(1031));
static_assert(cqyh::spell_variables::ColumnCount==12);
static_assert(cqyh::spell_variables::XSlot("X3")==2);
static_assert(cqyh::spell_variables::XSlot("X4")==3);
static_assert(cqyh::spell_variables::XSlot("satInitialCostValue")==-1);
static_assert(cqyh::spell_variables::ExtendedX("X5"));
static_assert(cqyh::spell_variables::ExtendedX("X12"));
static_assert(!cqyh::spell_variables::ExtendedX("X4"));
int main() { int slots[auetTotal] = {}; slots[auetType53] = 53; return slots[53] == 53 ? 0 : 1; }
