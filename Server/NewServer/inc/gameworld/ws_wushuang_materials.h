#pragma once
class CNpc;
class CRole;
struct DROP_CHANCE_DATA;
namespace cqyh::wushuang_materials {
int StonePrice();
bool SingleRollGroup(int group);
bool ExtraChance(CNpc* npc,CRole* killer,int deathCause,DROP_CHANCE_DATA& out);
}
