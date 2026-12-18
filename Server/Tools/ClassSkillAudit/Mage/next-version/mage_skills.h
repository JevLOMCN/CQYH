#pragma once
class CBullet;
class CCharacter;
class CSpellInstance;
namespace cqyh { namespace mage {
void Prepare(CCharacter* owner, CSpellInstance* spell);
void Committed(CCharacter* owner, CSpellInstance* spell);
int OnCast(CCharacter* owner, int family, int phase=0);
// Meteor reference has a strong first impact and two one-third followups.
// Preserve authored native first-impact coefficient; never mutate templates.
void BeforeDamage(CBullet* bullet);
void Resolved(CBullet* bullet);
}}
