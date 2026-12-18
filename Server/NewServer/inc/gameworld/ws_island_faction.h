#pragma once
#include <cstdint>

class CRole;
class CNpc;
class CScene;

namespace cqyh::island_faction {
const char* Dialog(CRole* role, CNpc* npc);
bool Select(CRole* role, CNpc* npc, int option, int& result);
bool CanGather(CRole* role, int id);
void Gathered(CRole* role, int id);
void Killed(CRole* role, CNpc* npc);
void Tick();
void BearTick(CNpc* npc);
void Flush();
bool CanAcceptDaily(CRole* role, int quest);
int DailyContribution(CRole* role);
std::uint32_t PendingBossTime(const CScene* scene,int templateId);
}
