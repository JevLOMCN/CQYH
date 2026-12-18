#pragma once
#include "ws_excellent_refine_npc.h"

namespace cqyh::excellent_npc {
inline void AddConfigured(int scene,const NPC_SINGLE_SPAWN_HEADER* native,
    std::array<bool,MAX_SINGLE_NPC_COUNT> used,std::map<INT32,std::vector<ADD_NPC_SPAWN_POINT>>& additions){
    const auto& placement=Config();
    if(!placement.valid||!placement.enabled||placement.map!=scene)return;
    const auto* definition=CDataManager<NPC_DATA>::GetInstance().GetData(placement.id);
    if(!definition||!definition->bInvincible||!definition->bNeverBeHit){
        ERR("excellent_npc missing/non-invulnerable configured template map=%d npc=%d; placement skipped",scene,placement.id);return;
    }
    const INT32 x=placement.x*POINT_PER_CM,y=placement.y*POINT_PER_CM,z=placement.z*POINT_PER_CM;
    constexpr INT64 clearance=192ll*POINT_PER_CM;
    auto overlap=[&](INT32 px,INT32 py,INT32 pz){
        const INT64 dx=INT64(x)-px,dy=INT64(y)-py,dz=INT64(z)-pz;
        return dz>=-256ll*POINT_PER_CM&&dz<=256ll*POINT_PER_CM&&dx*dx+dy*dy<clearance*clearance;
    };
    for(INT32 i=0;i<native->nNpcCount;++i){
        const auto& point=native->NpcTable[i];
        if(point.nNpcTemplateID==placement.id)return; // Never duplicate an authored/existing instance.
        if(point.IsAutoSpawn&&overlap(point.nX,point.nY,point.nZ)){
            ERR("excellent_npc configured point overlaps native single NPC map=%d npc=%d; skipped",scene,placement.id);return;
        }
    }
    auto& extra=additions[scene];
    for(const auto& point:extra){
        if(point.nTemplateID==placement.id)return;
        if(point.nID>=0&&point.nID<MAX_SINGLE_NPC_COUNT)used[point.nID]=true;
        if(point.bAutoSpawn&&overlap(point.nX,point.nY,point.nZ)){
            ERR("excellent_npc configured point overlaps additional NPC map=%d npc=%d; skipped",scene,placement.id);return;
        }
    }
    int id=0;while(id<MAX_SINGLE_NPC_COUNT&&used[id])++id;
    if(id==MAX_SINGLE_NPC_COUNT){ERR("excellent_npc no free single spawn index map=%d; skipped",scene);return;}
    ADD_NPC_SPAWN_POINT point{};point.nID=id;point.nTemplateID=placement.id;
    point.nX=x;point.nY=y;point.nZ=z;point.nDirection=placement.direction;
    point.bAutoSpawn=TRUE;point.bAutoRespawn=TRUE;point.bCanDropItem=FALSE;
    point.nSmallGroupID=point.nMediumGroupID=point.nLargeGroupID=-1;
    extra.push_back(point);
}
}
