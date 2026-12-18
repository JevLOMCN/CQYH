#pragma once
class CRole;
class CNpc;
namespace cqyh { namespace tianshi {
bool Handles(CNpc* npc);
bool Interact(CRole* role,CNpc* npc);
bool Select(CRole* role,CNpc* npc,int option,int& result);
void Tick(CRole* role);
void Forget(CRole* role);
}}
