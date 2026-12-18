#pragma once

#include <cstdint>

class CNpc;
class CRole;

namespace cqyh::elite_panel {
void OnAppeared(CNpc* npc);
void OnDied(CNpc* npc);
void OnRemoved(CNpc* npc);
void OnRespawnScheduled(CNpc* npc, std::int64_t frame);
void SendSnapshot(CRole* role);
void PublishChanges();
}
