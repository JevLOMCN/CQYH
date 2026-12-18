#pragma once
#include "ws_wushuang_policy.h"
class CRole;
class CCharacter;
class CSpell;
class CBullet;
class CNpc;
class CAuraInstance;
namespace cqyh::wushuang {
const Rules& Policy();
bool Unlocked(CRole* role);
State& Progress(CRole* role);
const data::Params* Mingwu(CRole* role,int id);
bool Assigned(CRole* role,int mingwu,int normalSpell);
void Refresh(CRole* role);
void Sync(CRole* role);
void Tick(CRole* role);
void Forget(CRole* role);
bool LearnBook(CRole* role,int item,int& result);
int Handle(CRole* role,const unsigned char* request,unsigned size);
void AddWP(CRole* role,int count);
std::vector<std::uint8_t> Save(CRole* role);
bool Load(CRole* role,const std::uint8_t* bytes,unsigned size);
// Actual native preparation/commit/damage lifecycle hooks, no Role ABI fields.
bool CanCast(CRole* role,int spell);
void Prepare(CCharacter*,CSpell*);
long long AttackValue(CBullet*,long long);
bool IsCopy(CBullet*);
bool IsCopySpell(CCharacter*,CSpell*);
void Dodge(CBullet*);
int Leech(CBullet*,int);
void ControlApplied(CCharacter*,int,CAuraInstance* aura=nullptr);
void AuraRemoved(CAuraInstance*,CCharacter*);
int Defense(CBullet*,int);
int HolyComponent(CCharacter*,CCharacter*,int);
void AdjustCost(CCharacter* role,CSpell* spell,int& mp);
void Committed(CCharacter* role,CSpell* spell);
void Outgoing(CBullet* bullet);
void Incoming(CBullet* bullet);
void AfterHit(CBullet* bullet,int actualDamage);
void Killed(CRole* role,CCharacter* target);
void CreatedBullet(CBullet* bullet,CCharacter* caster);
void ResetBullet(CBullet* bullet);
// The separate implementation must be linked before progression is enabled.
namespace effects {
bool Ready();
void Refresh(CRole* role);
void Tick(CRole* role);
void Forget(CRole* role);
void Cast(CRole* role,int spell);

}
}
