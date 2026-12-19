#pragma once
class CCharacter;
class CRole;
class CBullet;
class CSpell;
class CAura;
struct ExtraParam;
namespace cqyh { namespace warrior {
CSpell* SelectAttack(CCharacter*,CSpell*);
void TickHalfMoon(CRole*);
void AutoBell(CRole*);
void ForgetAutoBell(CRole*);
int OnCast(CCharacter*,int family,int phase=0);
void Incoming(CBullet*);
bool BlocksSlow(CCharacter* target,CCharacter* caster,CAura*,const ExtraParam*);
int ScaleLeech(CBullet*,int amount);
void ResetBullet(CBullet*);
void CapturePower(CBullet*);
void BeforeDamage(CBullet*);
void Resolved(CBullet*);
void ChargeHit(CCharacter*,CCharacter*);
int AttackDamage(CBullet*);
}}
