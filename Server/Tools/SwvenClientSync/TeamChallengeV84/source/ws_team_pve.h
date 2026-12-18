#pragma once
#include <string>
class CRole;
class CNpc;
class CScene;
namespace cqyh::team_pve {
const char* InteractionText(CRole*,CNpc*,std::string&);
bool SelectOption(CRole*,CNpc*,int,int&);
void RoleEntered(CRole*,CScene*);
void SceneTick(CScene*);
void SceneRemoved(CScene*);
void NpcDied(CNpc*,CRole* killer,int deathCause);
}
