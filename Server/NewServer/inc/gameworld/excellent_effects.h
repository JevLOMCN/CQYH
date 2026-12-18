#pragma once
class CRole;
class CCharacter;
class CSpell;
class CBullet;
class CAuraInstance;
class CNpc;
struct ModifierFunc;

namespace cqyh::excellent {
enum class DisplayUnit {Points,Milliseconds,BasisPoints};
struct DisplayAmount {int value;DisplayUnit unit;};
DisplayAmount ForDisplay(CRole* owner,int oneBasedGroup);
// A row is executable only when its actual server event is implemented.
bool ReadyAttribute(int attributeID);
ModifierFunc* Modifier385();
void Tick(CRole* owner);
void Forget(CRole* owner);
void Prepare(CCharacter* owner,CSpell* spell);
void Committed(CCharacter* owner,CSpell* spell);
void CooldownWritten(CCharacter* owner,CSpell* spell);
void BeforeDamage(CBullet* bullet);
void Outgoing(CBullet* bullet);
void Incoming(CBullet* bullet);
void AfterHit(CBullet* bullet,int actualDamage);
void Healing(CBullet* bullet);
int HotHealing(CAuraInstance* aura,CCharacter* caster,CCharacter* target,int healing);
int DotDamage(CAuraInstance* aura,CCharacter* caster,CCharacter* target,int damage);
void DotApplied(CAuraInstance* aura,CCharacter* caster,CCharacter* target,int actualDamage);
void AuraApplied(CAuraInstance* aura,CCharacter* caster,CCharacter* target);
void AuraRemoved(CAuraInstance* aura,CCharacter* target);
void AuraTimeup(CAuraInstance* aura,CCharacter* target);
void ResetAura(CAuraInstance* aura);
void NpcDied(CNpc* npc,int cause);
void ArmyConsumed(CCharacter* owner,CAuraInstance* aura,int count);
bool PreserveCrystal(CCharacter* owner,CAuraInstance* aura,int count);
void CreatedBullet(CBullet* bullet,CCharacter* caster);
void ResetBullet(CBullet* bullet);
bool IsCopy(CBullet* bullet);
bool IsCopySpell(CCharacter* caster,CSpell* spell);
void FixedDamage(CRole* owner,CCharacter* target,int sourceSpell,int raw,int attackType);
int HolyComponent(CCharacter* caster,CCharacter* target,int base);
int ResistancePoints(CRole* owner,bool physical);
int ResistanceRate(CCharacter* target,bool physical);
int ArmorPenetration(CBullet* bullet);
}
