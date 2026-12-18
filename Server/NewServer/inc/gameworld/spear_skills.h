#pragma once
class CCharacter;
class CBullet;
class CSpell;
class CSpellInstance;
namespace cqyh { namespace spear {
int OnCast(CCharacter*,int family);
CSpell* SelectAttack(CCharacter*,CSpell*);
int OnHit(CBullet*,int family);
int Accurate(CCharacter*,CCharacter*,int current);
void OnLethalDamage(CBullet*);
void Incoming(CBullet*);
void CastAccepted(CCharacter*,int spellID);
int SteedExit(CCharacter*);
bool SteedImmune(CCharacter*,CCharacter*,int spellID);
int Roar(CBullet*,bool after);
int CloudDamage(CBullet*);
int Decay(CCharacter*);
void DamageApplied(CCharacter* source,CCharacter* target,int loss,bool attack);
int HolyMax(CCharacter*);
void Outgoing(CBullet*);
int ThrustReady(CCharacter*,CSpell*); // -1: ordinary skill;0/1: charge gate
bool ConsumeThrust(CCharacter*,CSpellInstance*);
void SyncThrust(CCharacter*);
}}
