#pragma once
#include "role.h"
#include "game_world.h"
#include "spell_instance.h"
#include <cstdio>
namespace cqyh { namespace warrior_trace {
inline bool Enabled(){
 static const bool enabled=[](){auto* f=::fopen("commonconfig/setting/ws_warrior_attack_trace.enable","rb");if(!f)return false;::fclose(f);return true;}();
 return enabled;
}
inline void Record(CCharacter* owner,const char* stage,int skill,int serial,unsigned target,int detail=0,CSpellInstance* actual=nullptr){
 if(!owner||owner->GetObjType()!=otRole||(static_cast<CRole*>(owner)->GetClass()!=clsWarrior&&static_cast<CRole*>(owner)->GetClass()!=clsSpear)||!Enabled())return;
 static unsigned budget=20000;if(!budget)return;--budget;
 auto* pending=owner->GetPendingSpell();
 INF("[WarriorSwing] frame=%d role=%u stage=%s skill=%d serial=%d target=%u pending=%d move=%d detail=%d prepare=%d hard=%d rune=%d",
  CGameWorld::GetInstance().GetGameFrame(),owner->GetObjID(),stage,skill,serial,target,pending?pending->GetID():0,int(owner->GetMoveState()),detail,
  actual?actual->GetPrepareTimeMinFrm():-1,actual?actual->GetHardTimeFrm():-1,actual?actual->GetRuneSlot():-1);
}
}}
