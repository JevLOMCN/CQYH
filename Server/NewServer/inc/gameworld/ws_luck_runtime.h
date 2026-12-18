#pragma once

#include "ws_luck_policy.h"
#include <string>

class CRole;
class CCharacter;
class CScene;

namespace cqyh::luck {
void Sync(CRole* role);
void SetMode(CRole* role, bool open);
bool ApplyOption(CRole* role, int option);
void AddVeteranOptions(CRole* role, unsigned npcId, const char*& content, std::string& expanded);
bool ConsumeForDrop(CRole* role, CScene* scene, unsigned victimId);
void SendOwner(CRole* viewer, CCharacter* target);
void UpdateSelectedOwner(CCharacter* target);
}
