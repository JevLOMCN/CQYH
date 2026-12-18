#pragma once
#include "ws_dragon_policy.h"
class CRole;
class CNpc;
namespace cqyh { namespace dragon {
// Owner/session-bound sidecar: CRole layout and all existing save blocks stay
// unchanged. Progression is serialized in its own validated DG01 misc TLV.
State& Progress(CRole* role);
const ActiveEffects& ActiveFor(CRole* role);
void SyncTo(CRole* subject,CRole* viewer);
void Forget(CRole* role);
void Tick(CRole* role);
void Refresh(CRole* role);
void Sync(CRole* role);
int Power(CRole* role);
std::vector<std::uint8_t> Save(CRole* role);
bool LoadTail(CRole* role,const std::uint8_t* tail,unsigned size,unsigned offset);
int Handle(CRole* role,const std::uint8_t* request,unsigned size);
// Standard NPC dialogue options; all progression uses the native quest gates.
bool NpcInteraction(CRole* role,CNpc* npc);
bool NpcOption(CRole* role,CNpc* npc,int option,int& result);
}}
