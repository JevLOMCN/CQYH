#pragma once
#include "tabfile.h"
#include "game_world.h"
#include "scene_def.h"

namespace cqyh::excellent_npc {
// Operator settings are native centimetres, converted once to fixed points.
// They are an explicitly authorized reconstructed placement, not a recovered
// original-client spawn record. Changes take effect on a coordinated restart.
struct Placement { bool valid=false,enabled=false;int map=0,id=0,x=0,y=0,z=0,direction=0; };
inline const Placement& Config(){
    static const Placement placement=[] {
        Placement result;CTabFile table;char path[1024];int enabled=0;
        snprintf(path,sizeof(path),"%s/setting/ws_excellent_npc.txt",CGameWorld::GetInstance().GetConfigPath());
        if(!table.Init(path,1)||table.GetRowCount()!=1||
           !table.ReadData("Enabled",0,enabled)||!table.ReadData("Map",0,result.map)||
           !table.ReadData("NpcID",0,result.id)||!table.ReadData("X",0,result.x)||
           !table.ReadData("Y",0,result.y)||!table.ReadData("Z",0,result.z)||!table.ReadData("Dir",0,result.direction)||
           (enabled!=0&&enabled!=1)||result.map<=0||result.map>65535||result.id<=0||
           result.x<0||result.x>=MAX_SCENE_WIDTH/POINT_PER_CM||result.y<0||result.y>=MAX_SCENE_WIDTH/POINT_PER_CM||
           result.z<0||result.z>=65536||result.direction<0||result.direction>=MAX_DIRECTION_COUNT)return Placement{};
        result.enabled=enabled!=0;result.valid=true;return result;
    }();return placement;
}
}
