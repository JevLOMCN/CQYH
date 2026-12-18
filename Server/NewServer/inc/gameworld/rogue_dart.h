#pragma once
class CCharacter;
class CSpellInstance;
class CBullet;
namespace cqyh { namespace rogue_dart {
CCharacter* GetRecallTarget(CCharacter* caster);
void PrepareRecall(CCharacter* caster,CSpellInstance* spell,CCharacter* target);
bool IsRecall(CSpellInstance* spell);
int OnHit(CBullet* bullet);
int OnCast(CCharacter* caster,bool delayed);
}}
