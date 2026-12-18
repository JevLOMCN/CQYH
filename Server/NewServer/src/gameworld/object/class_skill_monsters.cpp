#include "stdafx.h"
#include "class_skill_monsters.h"
#include "npc.h"
#include "npc_data.h"
#include "tabfile.h"
#include "id_def.h"
#include <algorithm>
namespace cqyh { namespace class_skill {
bool HasMonsterFamily(CCharacter* target,unsigned mask,bool wildOnly)
{
    if(!target || target->GetObjType()!=otNpc)return false;
    CNpc* npc=static_cast<CNpc*>(target);
    if(wildOnly && (npc->GetHostID() || npc->IsSummoned() || npc->IsPet()))return false;
    if(mask==0)return true;
    static int families[MAX_NPC_ID];static bool loaded=false;
    if(!loaded)
    {
        loaded=true;std::fill(families,families+MAX_NPC_ID,-1);
        CTabFile table;
        if(table.Init("commonconfig/setting/class_skill_monsters.txt",0))
            for(int row=0;row<table.GetRowCount();++row)
            {
                int id=-1,family=-1;
                if(table.ReadData("TemplateID",row,id) && table.ReadData("Family",row,family)
                    && id>0 && id<MAX_NPC_ID && family>=0 && family<=6)families[id]=family;
            }
    }
    const NPC_DATA* data=npc->GetNpcData();
    if(!data || data->nTemplateID<=0 || data->nTemplateID>=MAX_NPC_ID)return false;
    const int family=families[data->nTemplateID];
    return family>=0 && (mask&(1u<<family))!=0;
}
int NpcQuality(CCharacter* target)
{
    return target && target->GetObjType()==otNpc?static_cast<CNpc*>(target)->GetQuality():-1;
}
}}
