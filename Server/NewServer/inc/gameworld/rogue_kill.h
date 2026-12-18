#pragma once
class CRole;
class CCharacter;
class CBullet;
namespace cqyh { namespace rogue_kill {
void OnKill(CRole* owner,CCharacter* victim);
int OnPrecisionHit(CBullet* bullet);
void OnCombatHit(CBullet* bullet);
void OnLethalDamage(CBullet* bullet);
int DrugRecovery(CCharacter* owner,int amount,bool mana);
}}
