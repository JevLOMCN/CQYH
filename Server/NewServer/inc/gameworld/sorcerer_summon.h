#pragma once
class CCharacter;
class CNpc;
class CRole;
class CBullet;
struct ModifierFunc;
namespace cqyh { namespace sorcerer_summon {
ModifierFunc* Modifier264();
// Modifier264: the normal cast path has already checked cost/CC/map/target.
int Summon(CCharacter* caster);
// Called before CNpc's normal main loop. False means DeleteSelf was requested.
bool Tick(CNpc* npc);
void Forget(CNpc* npc);
void OnKill(CRole* owner, CCharacter* victim);
void OnDamage(CBullet* bullet, CCharacter* target);
void Unequip(CRole* owner);
void ForgetOwner(CRole* owner);
} }
