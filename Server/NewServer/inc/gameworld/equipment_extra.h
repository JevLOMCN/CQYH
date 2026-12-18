#pragma once
class CRole;
class CCharacter;
class CBullet;
class CAuraInstance;
struct ModifierFunc;
namespace cqyh::equipment_extra {
ModifierFunc* Modifier386();
bool ReadyAttribute(int attributeID);
// Current-client wire IDs; never index the native CHAR_ATTR array with these.
int Value(CRole* role,int wireID);
// Percent-only client projection; combat always uses Value(raw points).
int DisplayValue(CRole* role,int wireID);
int MagicAccurate(CRole* role);
int ArmorPenetration(CRole* role,int attackType); // basis points
void Applied(CRole* role,CBullet* bullet,int actualDamage,bool killed);
void Tick(CRole* role);
void Forget(CRole* role);
void AuraTimeup(CAuraInstance* aura,CCharacter* target);
void AuraRemoved(CAuraInstance* aura,CCharacter* target);
}
