#pragma once
class CCharacter;
class CBullet;
class CNpc;
class CRole;
class CSpellInstance;
namespace cqyh { namespace taoist {
// Called only from native modifier268 after normal cast validation and cost.
int OnCast(CCharacter* caster, int family, int phase);
bool PreparePhantomSwap(CCharacter* caster, CSpellInstance* spell);
bool IsPhantomSwap(CSpellInstance* spell);
void AdjustDamage(CBullet* bullet);
void AddHolyDamage(CBullet* bullet);
bool TickMoon(CNpc* npc);
int CorePetCount(CRole* owner);
bool CanSummonCore(CRole* owner, int spellId, int baseLimit);
void EnhanceCorePet(CRole* owner, CNpc* pet, bool newborn=false);
void AfterCast(CCharacter* caster, CSpellInstance* spell);
void BeforeApplyDamage(CBullet* bullet);
void AfterDamage(CBullet* bullet);
} }
