#pragma once
#include <vector>
#include <cstdint>
struct ItemInfo;
class CCharacter;
class CRole;
class CHero;
class ISpellBook;
class CSpellInstance;
namespace ExternalMessage { struct G2C_SYNC_ROLE_DATA; }
namespace cqyh { namespace sorcerer_clone {
bool DamageAllowed(CCharacter* caster,CCharacter* target);
bool Summon(CCharacter*, CSpellInstance*);
bool Tick(CHero*);
void Forget(CHero*);
void ForgetOwner(CRole*);
void OwnerFrame(CRole*);
ISpellBook* Book(CHero*);
int WeaponType(CHero*);
bool Appearance(CHero*, ExternalMessage::G2C_SYNC_ROLE_DATA&);
bool Equipment(CHero*, std::vector<ItemInfo>&, std::vector<std::uint16_t>&);
} }
