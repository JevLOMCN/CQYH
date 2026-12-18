#pragma once

class CBullet;
class CSpell;
class CCharacter;

namespace cqyh { namespace archer_double_shot {
// True means this exact passive child was handled instead of cast inline.
bool TryQueue(CBullet* source, CSpell* child);
void Tick(CCharacter* owner);
void Cancel(CCharacter* owner);
}}
