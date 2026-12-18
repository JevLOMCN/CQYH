#pragma once
#include <string>
class CRole;
class CBullet;
class CNpc;
class CScene;
namespace cqyh::rift {
const char* InteractionText(CRole*, CNpc*, std::string&);
bool SelectOption(CRole*, CNpc*, int, int&);
bool TournamentOpponents(CRole*,CRole*);
void TournamentKill(CRole*,CRole*);
void RoleEntered(CRole*,CScene*);
void SceneTick(CScene*);
void ResolveDamage(CBullet*);
void RoleLeaving(CRole*,CScene*);
void SceneRemoved(CScene*);
void NpcDied(CNpc*,CRole*,int);
}
