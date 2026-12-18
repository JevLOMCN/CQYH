// WS quest-window teleport. Native indexed fly zones keep their existing path.
#include "npc.h"
#include "scene.h"
#include "scene_file_mgr.h"
#include "ws_quest_locations.h"
#include <fstream>
#include <sstream>
#include <map>
namespace {
struct WsQuestTeleportRule { int item, count, npc, map; int x=0,y=0,z=0,radius=8; };
struct WsQuestStageRoute { int kind=0,index=0; WsQuestTeleportRule rule{}; };
const std::map<int,std::vector<WsQuestStageRoute>>& WsQuestStageRoutes() {
    static const auto routes=[] {
        std::map<int,std::vector<WsQuestStageRoute>> out;
        std::ifstream in("commonconfig/setting/ws_quest_navigation.txt");
        std::string line;
        if(!std::getline(in,line)||line!="# WS_QUEST_NAVIGATION_V1") {
            CRI("Missing WS state-specific quest navigation metadata");return out;
        }
        std::size_t count=0;
        while(std::getline(in,line)) {
            if(line.empty()||line[0]=='#')continue;
            int quest=0;WsQuestStageRoute route;auto& r=route.rule;std::istringstream row(line);
            if(!(row>>quest>>route.kind>>route.index>>r.item>>r.count>>r.npc>>r.map>>r.x>>r.y>>r.z)
                ||quest<=0||(route.kind!=0&&route.kind!=1&&route.kind!=3&&route.kind!=9)
                ||route.index<0||route.index>=MAX_CONDITION_PER_QUEST
                ||r.item<0||r.count<0||r.count>32767||(r.item>0)!=(r.count>0)
                ||r.npc<0||r.map<=0||(r.npc==0&&(r.x<=0||r.y<=0||r.z<=0))||++count>10000) {
                out.clear();CRI("Invalid WS state-specific quest navigation rule");return out;
            }
            row>>std::ws;if(!row.eof()){out.clear();CRI("Trailing WS quest navigation data");return out;}
            for(const auto& old:out[quest])if(old.kind==route.kind&&old.index==route.index) {
                out.clear();CRI("Duplicate WS quest navigation rule");return out;
            }
            r.radius=5;out[quest].push_back(route);
        }
        INF("loaded %u state-specific WS quest navigation routes",unsigned(count));return out;
    }();return routes;
}

bool WsSelectQuestStage(CRole* role,int quest,WsQuestTeleportRule& selected) {
    const auto& routes=WsQuestStageRoutes();const auto found=routes.find(quest);
    if(found==routes.end())return false;
    auto& list=role->GetQuestList();const auto* accepted=list.GetAcceptedQuest(quest);
    const auto* data=CDataManager<QUEST_DATA>::GetInstance().GetData(quest);
    if(!accepted||!data)return false;
    const bool ready=list.CanNavigateToFinish(quest)==errSuccess;
    if(ready)for(const auto& route:found->second)if(route.kind==9) {
        selected=route.rule;return true;
    }
    const WsQuestTeleportRule* fallback=nullptr;
    for(const auto& route:found->second) {
        const int i=route.index;
        if(route.kind==9) {if(ready){selected=route.rule;return true;}continue;}
        if(ready&&route.kind!=0)continue;
        if(route.kind==1&&accepted->nKillNpcCount[i]<data->nCheckKillNpcCnt[i]) {selected=route.rule;return true;}
        if(route.kind==3&&data->nCheckItemID[i]>0&&role->GetItemBag()->GetItemCount(data->nCheckItemID[i])<data->nCheckItemCount[i]) {selected=route.rule;return true;}
        if(route.kind==0)fallback=&route.rule;
    }
    if(fallback){selected=*fallback;return true;}
    // Pure arrival rules are kept separately. Never silently return an
    // unfinished kill/collection quest to its acceptance NPC.
    return false;
}
const std::map<int, WsQuestTeleportRule>& WsQuestTeleportRules() {
    static const auto rules = [] {
        std::map<int, WsQuestTeleportRule> result;
        std::ifstream file("commonconfig/setting/ws_quest_teleports.txt");
        std::string line;
        if (!std::getline(file,line) || line != "# WS_QUEST_TELEPORT_V1") {
            CRI("WS quest teleport metadata missing or invalid"); return result;
        }
        while (std::getline(file,line)) {
            if (line.empty() || line[0]=='#') continue;
            std::istringstream row(line); int quest=0; WsQuestTeleportRule rule{};
            if (!(row>>quest>>rule.item>>rule.count>>rule.npc>>rule.map) ||
                quest<=0 || rule.item<0 || rule.npc<=0 || rule.map<0 ||
                rule.count<0 || rule.count>32767 || (rule.item>0)!=(rule.count>0) ||
                result.size()>=10000 || !result.emplace(quest,rule).second) {
                result.clear(); CRI("Invalid WS quest teleport rule"); return result;
            }
            row>>std::ws;
            if (!row.eof()) { result.clear(); CRI("Trailing WS quest teleport data"); return result; }
        }
        INF("loaded %u WS quest teleport rules", static_cast<unsigned>(result.size()));
        return result;
    }();
    return rules;
}
struct WsQuestTeleportNpcFinder {
    CRole* owner; const WsQuestTeleportRule& rule; CNpc* found=nullptr;
    BOOL operator()(UINT32, CNpc* npc) {
        if (!npc || !npc->GetNpcData() || npc->IsDead() ||
            npc->GetNpcData()->nTemplateID!=rule.npc || !npc->GetScene()) return TRUE;
        CScene* scene=npc->GetScene();
        if (scene->GetServerGroup()!=owner->GetScene()->GetServerGroup() ||
            (rule.map>0 && scene->GetSceneTempID()!=rule.map)) return TRUE;
        const SCENE_DATA* data=scene->GetSceneData();
        // Do not jump into another player's private instance.
        if (!data || (scene!=owner->GetScene() && data->nType!=estStatic && data->nType!=estLine)) return TRUE;
        if (!found || scene==owner->GetScene()) found=npc;
        return TRUE;
    }
};
struct WsQuestTeleportSceneFinder {
    CRole* owner;int map;CScene* found=nullptr;
    BOOL operator()(UINT64,CScene* scene) {
        if(!scene||scene->GetSceneTempID()!=map||scene->GetServerGroup()!=owner->GetScene()->GetServerGroup())return TRUE;
        const auto* data=scene->GetSceneData();
        if(!data||(scene!=owner->GetScene()&&data->nType!=estStatic&&data->nType!=estLine))return TRUE;
        if(!found||scene==owner->GetScene()||(found!=owner->GetScene()&&scene->GetSceneID()<found->GetSceneID()))found=scene;
        return TRUE;
    }
};
void WsTeleportToQuest(CRole* owner, int quest) {
    if (!owner) return;
    const auto fail=[&](int error) { owner->ErrorCodeNotify(error,quest,0); };
    if (owner->GetState()!=rsPlaying || !owner->GetScene()) { fail(errJumpWrongState);return; }
    if (owner->IsDead()) { fail(errJumpDead);return; }
    if (owner->IsCasting()) { fail(errJumpCasting);return; }
    if (owner->GetStall()->GetStallState()!=essNotOpen) { fail(errJumpStallOpen);return; }
    if (owner->GetTrade()->IsTrading()) { fail(errJumpTrading);return; }
    if (owner->GetScene()->GetSceneData()->bCannotUseScroll) { fail(errJumpSceneFobidden);return; }
    const auto hint=[&](const char* msg){owner->Say(owner->GetObjID(),cltTvShow,msg);};
    const auto stageUnavailable=[&](){hint(reinterpret_cast<const char*>(u8"当前任务阶段没有可传送的目标。"));};
    const auto noRoute=[&](){hint(reinterpret_cast<const char*>(u8"该任务暂未开放传送。"));};
    const auto* dataQuest=CDataManager<QUEST_DATA>::GetInstance().GetData(quest);
    if (!dataQuest) {noRoute();return;}
    const auto* active=owner->GetQuestList().GetAcceptedQuest(quest);
    if (!active) {hint(reinterpret_cast<const char*>(u8"请先接取该任务。"));return;}
    struct Policy {int quest,token;bool advancedAllowed,useObjectives;};
    static constexpr Policy policies[]={
#include "ws_tracker_policy.inc"
    };
    const Policy* policy=nullptr;
    for(const auto& p:policies)if(p.quest==quest){policy=&p;break;}
    WsQuestTeleportRule rule{};
    if (policy && policy->useObjectives) {
        // Tracker links also occur on guide and daily quests. Their server
        // quest type does not determine the active objective or destination.
        struct Route {int quest,index,npc,count,map,x,y,z;};
        static constexpr Route routes[]={
#include "ws_emergency_routes.inc"
        };
        const bool ready=owner->GetQuestList().CanNavigateToFinish(quest)==errSuccess;
        bool hasKills=false;
        for(const auto& dest:routes) {
            if(dest.quest!=quest)continue;
            const int i=dest.index;
            if(i==-1) {
                if(ready || !hasKills)rule={policy->token,1,dest.npc,dest.map};
                break;
            }
            hasKills=true;
            if(i<0 || i>=MAX_CONDITION_PER_QUEST || dataQuest->nCheckKillNpcID[i]!=dest.npc ||
               dataQuest->nCheckKillNpcCnt[i]!=dest.count){stageUnavailable();return;}
            if(ready || active->nKillNpcCount[i]>=dest.count)continue;
            rule={policy->token,1,0,dest.map,dest.x,dest.y,dest.z,5};
            break;
        }
        if(!rule.map){stageUnavailable();return;}
    } else if (quest >= 1901 && quest <= 1954) {
        // Only the first unmet objective is eligible. No return-to-NPC fallback.
        if (!WsSelectQuestStage(owner,quest,rule) || rule.npc!=0 || rule.item!=2326 || rule.count!=1) {
            stageUnavailable();return;
        }
    } else {
        const auto& locations=cqyh::quest_locations::Rules();const auto location=locations.find(quest);
        if(location!=locations.end()) {
            const auto& r=location->second;if(!(r.flags&1)){noRoute();return;}
            rule={r.item,r.count,r.npc,r.map,r.x,r.y,r.z,r.radius};
        } else {
            const auto& rules=WsQuestTeleportRules();auto it=rules.find(quest);
            if(it==rules.end()){noRoute();return;}rule=it->second;
        }
        WsQuestTeleportRule stage{};
        if(WsSelectQuestStage(owner,quest,stage)) {
            // Costs remain defined by the existing authoritative teleport rule.
            // A newly generated destination cannot silently change the price.
            if(stage.item!=rule.item||stage.count!=rule.count){stageUnavailable();return;}
            rule=stage;
        } else if(WsQuestStageRoutes().find(quest)!=WsQuestStageRoutes().end()
            &&(location==locations.end()||!(location->second.flags&2))) {
            stageUnavailable();return;
        }
    }
    CItemBag* bag=owner->GetItemBag();
    if(policy) {
        if(rule.item!=policy->token || rule.count!=1){noRoute();return;}
        if(policy->advancedAllowed && rule.item==2326 && bag->GetItemCount(2326,FALSE)<1)
            rule.item=2396;
    }
    if (rule.item>0 && bag->GetItemCount(rule.item,FALSE)<rule.count) { fail(errQuestNotEnoughItem);return; }
    CScene* scene=nullptr;
    INT32 x=0,y=0,z=0;
    if(rule.npc>0) {
        WsQuestTeleportNpcFinder finder{owner,rule};CGameWorld::GetInstance().TraverseNpc(finder);
        if(!finder.found){fail(errJumpWrongPos);return;}
        scene=finder.found->GetScene();x=finder.found->GetX()+GRID_WIDTH;y=finder.found->GetY();z=finder.found->GetZ()+GRID_WIDTH;
    } else {
        WsQuestTeleportSceneFinder finder{owner,rule.map};CGameWorld::GetInstance().TraverseScene(finder);
        scene=finder.found;if(!scene){fail(errJumpWrongPos);return;}
        x=rule.x*POINT_PER_CM;y=rule.y*POINT_PER_CM;z=(rule.z+128)*POINT_PER_CM;
    }
    CSceneStaticData* data=CSceneFileMgr::GetInstance().GetStaticData(scene->GetSceneTempID());
    INT32 points[1][3]{};
    if (!data || !data->GetNearestAvailablePos(x,y,z,rule.npc>0?8:3,1,points)) { fail(errJumpWrongPos);return; }
    const int before=rule.item>0 ? bag->GetItemCount(rule.item,FALSE):0;
    // Destination and state are validated before consuming the token. Both
    // paths retain native scene entry and the real client load acknowledgement.
    const BOOL jumped=scene==owner->GetScene()
        ? owner->JumpTo(points[0][0],points[0][1],points[0][2],owner->GetFaceDirection())
        : CGameWorld::GetInstance().JumpTo(owner,scene->GetSceneTempID(),scene->GetSceneID(),
            points[0][0],points[0][1],points[0][2],owner->GetFaceDirection());
    if (!jumped) { fail(errJumpWrongPos);return; }
    if (rule.item>0) {
        const int result=bag->DeleteItemId(rule.item,static_cast<INT16>(rule.count),ITEMLOG_USE_ITEM,FALSE,0);
        if (result!=errSuccess) { CRI("WS quest teleport token deletion failed role=%u quest=%d error=%d",owner->GetObjID(),quest,result);fail(result);return; }
    }
    INF("WS quest teleport role=%u quest=%d token=%d count=%d before=%d after=%d scene=%d pos=(%d,%d,%d)",
        owner->GetObjID(),quest,rule.item,rule.count,before,rule.item>0?bag->GetItemCount(rule.item,FALSE):0,
        scene->GetSceneTempID(),points[0][0],points[0][1],points[0][2]);
}
}
