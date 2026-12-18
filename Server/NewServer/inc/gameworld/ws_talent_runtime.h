#pragma once
#include "ws_talent_policy.h"
#include "ws_talent_effect_policy.h"
class CRole;
class CBullet;
class CWsTalent {
 cqyh::talent::State state_;
 std::array<int,128> applied_{};
 std::uint64_t nextTick_=0,nextPhysicalRecovery_=0,nextMagicalRecovery_=0;
 bool Has(CRole* role,int buff)const;
 void ClearSlot(CRole* role,int slot);
 bool Consume(CRole* role,int item,int count);
public:
 void Reset(){state_=cqyh::talent::State{};applied_.fill(0);nextTick_=nextPhysicalRecovery_=nextMagicalRecovery_=0;}
 const cqyh::talent::State& State()const{return state_;}
 bool Load(const unsigned char* p,unsigned size){return state_.Load(p,size);}
 std::vector<std::uint8_t> Save()const{return state_.Save();}
 void Refresh(CRole* role);
 bool Activate(CRole* role,int completedQuest);
 void RestoreCompletedQuests(CRole* role);
 void Tick(CRole* role);
 cqyh::talent::ExtendedStats Extended(CRole* role)const;
 std::array<int,8> DisplayAttributes(CRole* role)const;
 int PotionRate(CRole* role,bool instant)const;
 bool FreeMana(CRole* role)const;
 void Outgoing(CRole* role,CBullet* bullet);
 void Incoming(CRole* role,CBullet* bullet);
 void Applied(CRole* role,CBullet* bullet,int actualDamage,bool killed);
 cqyh::talent::Result Handle(CRole* role,int message,int slot,int parameter);
};
