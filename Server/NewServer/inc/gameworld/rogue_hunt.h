#pragma once
class CBullet;
class CCharacter;
namespace cqyh { namespace rogue_hunt {
int OnAttack(CBullet* bullet, bool afterDamage);
int OnCast(CCharacter* owner);
void TargetDied(CCharacter* target);
}}
