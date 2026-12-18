#include "stdafx.h"
#include "ws_wushuang_materials.h"
#include "npc.h"
#include "npc_data.h"
#include "role.h"
#include "scene.h"
#include "drop_group_data.h"
#include "drop_manager.h"
#include <array>
#include <fstream>
#include <sstream>
#include <string>

namespace cqyh::wushuang_materials {
namespace {
struct Config {bool valid=false;int enabled=0,stonePrice=0,chance=0,group=0;std::array<int,4> bosses{};};
const Config& Settings(){
    static const Config result=[](){
        Config c;std::ifstream file("commonconfig/setting/ws_wushuang_materials.txt");std::string line,key,extra;unsigned seen=0;
        if(!file){ERR("WP material configuration missing; material additions disabled");return c;}
        while(std::getline(file,line)){
            if(line.empty()||line[0]=='#')continue;std::istringstream input(line);if(!(input>>key))continue;
            int value=0;unsigned bit=0;int* destination=nullptr;
            if(key=="Enabled"){bit=1;destination=&c.enabled;}
            else if(key=="StarStoneGold"){bit=2;destination=&c.stonePrice;}
            else if(key=="FragmentChancePPM"){bit=4;destination=&c.chance;}
            else if(key=="FragmentDropGroup"){bit=8;destination=&c.group;}
            else if(key=="Bosses"){
                bit=16;if(seen&bit||!(input>>c.bosses[0]>>c.bosses[1]>>c.bosses[2]>>c.bosses[3])||input>>extra){ERR("WP invalid boss configuration; additions disabled");return Config{};}seen|=bit;continue;
            }else{ERR("WP unknown material configuration key; additions disabled");return Config{};}
            if((seen&bit)||!(input>>value)||input>>extra){ERR("WP malformed material configuration; additions disabled");return Config{};}*destination=value;seen|=bit;
        }
        // Scope is constrained to the four actual current-client ItemSource
        // bosses; a config typo must not introduce a global material farm.
        constexpr std::array<int,4> known={2766,2788,2730,2967};
        if(seen!=31||c.enabled<0||c.enabled>1||c.stonePrice<=0||c.stonePrice>MAX_MONEY||c.chance<0||c.chance>1000000||c.group!=90697400||c.bosses!=known){ERR("WP material configuration out of bounds; additions disabled");return Config{};}
        c.valid=true;return c;
    }();return result;
}
}
int StonePrice(){const auto& c=Settings();return c.valid&&c.enabled?c.stonePrice:0;}
bool SingleRollGroup(int group){const auto& c=Settings();return c.valid&&c.enabled&&group==c.group;}
bool ExtraChance(CNpc* npc,CRole* killer,int deathCause,DROP_CHANCE_DATA& out){
    const auto& c=Settings();if(!c.valid||!c.enabled||!c.chance||!npc||!killer||!npc->GetNpcData())return false;
    if(deathCause!=cdrSpell&&deathCause!=cdrAura&&deathCause!=cdrLeech)return false;
    if(!npc->IsDead()||npc->GetHp()>0||npc->GetHostID()||npc->IsPet()||npc->IsSummoned()||!npc->GetScene()||npc->GetScene()!=killer->GetScene()||killer->IsLoading())return false;
    const int id=npc->GetNpcData()->nTemplateID;bool supported=false;for(int i:c.bosses)supported|=i==id;if(!supported)return false;
    const auto* group=CDropManager::GetInstance().GetData(c.group);
    if(!group||!group->m_bEnabled||group->m_nDataCount<=0||group->m_nTotalWeight<=0)return false;
    // The parent CNpc::Die call still enforces profit, normal drop generation,
    // running scene and authored spawn permission. Add to its SAME native
    // GenerateDrops call so ownership/team/FCM/gold-pool/privilege/lucky reward
    // processing is neither bypassed nor consumed a second time.
    out={};out.nDropGroupID=c.group;out.nDropChance=c.chance;return true;
}
}
