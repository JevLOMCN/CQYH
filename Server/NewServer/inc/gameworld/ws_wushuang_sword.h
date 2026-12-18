#pragma once
class CRole;
class CCharacter;
class CBullet;
namespace cqyh::wushuang_sword {
bool Ready();
bool Cast(CRole* role,int level);
void Tick(CRole* role);
void Forget(CRole* role);
// Input/output are positive pending owner damage. Only real HP transferred to
// the living sword pet is subtracted; insufficient pet HP remains on owner.
int Incoming(CRole* role,int positiveDamage);
void Applied(CBullet* bullet,CCharacter* caster,int actualDamage);
}
