#pragma once
class CCharacter;
class CRole;
class CNpc;
class CBullet;
namespace cqyh { namespace rogue_guard {
int Summon(CCharacter* caster);
int Share(CBullet* bullet);
bool Tick(CNpc* npc);
void Forget(CNpc* npc);
void ForgetOwner(CRole* owner);
}}
