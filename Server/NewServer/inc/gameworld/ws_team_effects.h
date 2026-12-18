#pragma once
class CCharacter;
class CSpellInstance;
namespace cqyh::team_pve {
void Prepare(CCharacter*,CSpellInstance*);
void Committed(CCharacter*,CSpellInstance*);
void Damage(CCharacter*,CCharacter*,int,int,INT32&);
}
