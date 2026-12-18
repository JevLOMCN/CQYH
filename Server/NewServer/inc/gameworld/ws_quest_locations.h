#pragma once
#include "role.h"
#include "game_world.h"
#include "message_handler.h"
#include <fstream>
#include <sstream>
#include <map>
#include <vector>

namespace cqyh::quest_locations {
struct Rule {
    int quest=0,item=0,count=0,npc=0,map=0,x=0,y=0,z=0,radius=0,flags=0,mode=0,next=0;
};
inline const std::map<int,Rule>& Rules() {
    static const auto rules=[] {
        std::map<int,Rule> out;
        std::ifstream in("commonconfig/setting/ws_quest_locations.txt");
        std::string line;
        if(!std::getline(in,line)||line!="# WS_QUEST_LOCATIONS_V1") {
            CRI("Missing WS quest locations metadata");return out;
        }
        while(std::getline(in,line)) {
            if(line.empty()||line[0]=='#')continue;
            Rule r;std::istringstream row(line);
            if(!(row>>r.quest>>r.item>>r.count>>r.npc>>r.map>>r.x>>r.y>>r.z>>r.radius>>r.flags>>r.mode>>r.next)
                ||r.quest<=0||r.item<0||r.count<0||r.count>32767||(r.item>0)!=(r.count>0)
                ||r.npc<0||r.map<0||(r.npc==0&&(r.map<=0||r.x<=0||r.y<=0||r.z<=0))
                ||r.radius<1||r.radius>8||r.flags<1||r.flags>3||r.mode<0||r.mode>2||r.next<0
                ||((r.flags&2)!=0 && (r.npc!=0||r.mode==0))
                ||out.size()>=10000||!out.emplace(r.quest,r).second) {
                out.clear();CRI("Invalid WS quest location metadata");return out;
            }
            row>>std::ws;if(!row.eof()){out.clear();CRI("Trailing WS quest location data");return out;}
        }
        INF("loaded %u WS quest location rules",unsigned(out.size()));return out;
    }();return rules;
}
inline bool Near(CRole* role,const Rule& r) {
    if(!role||!role->GetScene()||role->GetSceneTempID()!=r.map)return false;
    const INT64 radius=INT64(r.radius)*GRID_WIDTH;
    const INT64 dz=INT64(role->GetZ())-INT64(r.z)*POINT_PER_CM;
    return dz>=-INT64(8)*GRID_WIDTH&&dz<=INT64(8)*GRID_WIDTH
        &&g_GetDistance2D(role->GetX(),role->GetY(),r.x*POINT_PER_CM,r.y*POINT_PER_CM)<=radius*radius;
}
inline bool CanCompleteHere(CRole* role,int quest) {
    const auto& rules=Rules();const auto i=rules.find(quest);
    return i==rules.end()||i->second.mode!=2||Near(role,i->second);
}
inline void Tick(CRole* role) {
    if(!role||role->GetState()!=rsPlaying||role->IsDead()||!role->GetScene())return;
    // Index once: players check only arrival points on their current map,
    // rather than scanning all quests or walking the world's NPC collection.
    static const auto byMap=[] {
        std::map<int,std::vector<const Rule*>> out;
        for(const auto& [id,r]:Rules())if(r.flags&2)out[r.map].push_back(&r);
        return out;
    }();
    const auto map=byMap.find(role->GetSceneTempID());if(map==byMap.end())return;
    auto& quests=role->GetQuestList();
    for(const Rule* r:map->second) {
        const auto* accepted=quests.GetAcceptedQuest(r->quest);
        if(!accepted||!Near(role,*r))continue;
        const auto* data=CDataManager<QUEST_DATA>::GetInstance().GetData(r->quest);if(!data)continue;
        if(data->nExploreVarID>=0&&data->nExploreVarID<MAX_VARIABLE_PER_QUEST
            &&accepted->nVariable[data->nExploreVarID]!=1)
            quests.SetVariable(accepted,data->nExploreVarID,1);
        if(r->mode!=2||quests.CanComplete(r->quest)!=errSuccess)continue;
        if(quests.Complete(r->quest)!=errSuccess)continue;
        CCliMessageHandler::GetInstance().DoDLCompleteQuest(role,r->quest);
        if(r->next>0&&!quests.GetAcceptedQuest(r->next)&&!quests.IsQuestCompleted(r->next)
            &&quests.CanAccept(r->next,qatPublish,0)==errSuccess)quests.Accept(r->next);
    }
}
}
