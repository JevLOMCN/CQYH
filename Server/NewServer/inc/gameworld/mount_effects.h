#pragma once
class CRole;
class CCharacter;
class CAura;
class CBullet;
struct ExtraParam;
namespace cqyh { namespace mount {
// Applies supported authored mount/soul effects, deduplicated by actual ownership.
void RefreshEffects(CRole* role);
void DismountEffects(CRole* role, int previousMount);
int RidingRate(CRole* role,int authoredRate);
void Tick(CRole*);
bool BlocksSlow(CCharacter*,CCharacter*,CAura*,const ExtraParam*);
long long Defense(CCharacter*,long long);
long long Resistance(CCharacter*,long long);
void Outgoing(CBullet*);
int OnCast(CCharacter*,int);
bool SelectPegasusDestination(CRole*,int);
void Incoming(CBullet*);
void Resolved(CBullet*);
int BeforeHpLoss(CCharacter*,int);
int DotDamage(CCharacter*,int auraID,int resistType,int);
void Forget(CRole*);
int HolyComponent(CCharacter*,CCharacter*,int);
} }
