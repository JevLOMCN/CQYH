#pragma once
class CCharacter;
class CSpellInstance;
class CBullet;
namespace cqyh { namespace rogue_cold {
void Prepare(CCharacter*,CSpellInstance*,CCharacter*);
int OnCast(CCharacter*,bool critical);
void OnHit(CBullet*);
}}
