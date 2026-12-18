#pragma once

#include <string>

class CNpc;
class CRole;
class CScene;

namespace cqyh::chapter_npc {
const char* InteractionText(CRole* role, CNpc* npc, std::string& storage);
bool SelectOption(CRole* role, CNpc* npc, int option, int& result);
void NodeAppeared(CNpc* npc);
void NodeDied(CNpc* npc);
void NodeRemoved(CNpc* npc);
void ForestRoleEntered(CRole* role, CScene* scene);
void ForestSceneTick(CScene* scene);
void ForestSceneRemoved(CScene* scene);
void ForestBossDied(CNpc* npc, CRole* killer);
}
