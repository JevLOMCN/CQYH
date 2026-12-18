#pragma once
class CCharacter;
class CSpellInstance;
namespace cqyh { namespace rogue_blink {
void Arrived(CCharacter*,CSpellInstance*);
int Pulse(CCharacter*);
void Forget(CCharacter*);
}}
