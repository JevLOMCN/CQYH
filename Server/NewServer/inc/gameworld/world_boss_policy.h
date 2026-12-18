#pragma once
#include "npc.h"
#include "npc_data.h"
#include "char_def.h"
#include "npc_def.h"

namespace cqyh::world_boss {
// Quality alone also includes signs, gates and story actors. Combat species
// plus ownership excludes those and all player pets. The dragon's authored
// clone keeps its original temporary lifecycle and never gains a world slot.
inline bool Persistent(const NPC_DATA* data) {
    return data && data->nQuality == nqBoss && data->nSpecies >= spcHumanlike
        && data->nSpecies <= spcElements
        && data->nTemplateID != 5284 // dragon clone
        && data->nTemplateID != 5298 // authored fake Hongmo
        && data->nTemplateID != 5302 // authored fake Zuma
        && data->nTemplateID != 5299 // invisible summoned controller
        && data->nTemplateID != 5303; // summoned Zuma phase actor
}
inline bool Persistent(CCharacter* character) {
    if (!character || character->GetObjType() != otNpc) return false;
    auto* npc = static_cast<CNpc*>(character);
    return !npc->GetHostID() && !npc->IsSummoned() && Persistent(npc->GetNpcData());
}
}
