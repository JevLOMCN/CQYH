#pragma once
class CRole;
class CNpc;
namespace cqyh::wushuang_npc {
bool Handles(CRole* role,CNpc* npc);
bool Interact(CRole* role,CNpc* npc);
bool Select(CRole* role,CNpc* npc,int option,int& result);
}
