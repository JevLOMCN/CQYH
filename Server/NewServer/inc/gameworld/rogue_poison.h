#pragma once
class CCharacter;
class CSpell;
class CBullet;
namespace cqyh { namespace rogue_poison {
bool Restricted(CCharacter*,CSpell*);
void OnCastSuccess(CCharacter*,CSpell*);
void AfterDefense(CBullet*);
}}
