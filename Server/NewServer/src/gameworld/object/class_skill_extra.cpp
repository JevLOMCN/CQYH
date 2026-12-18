#include "stdafx.h"
#include "class_skill_extra.h"
#include "game_world.h"
#include "tabfile.h"
#include <map>
#include <tuple>
#include <cstdlib>
namespace cqyh { namespace class_skill {
namespace {
using Key=std::tuple<int,int,int,int>;
using Values=std::map<Key,int>;
Values Load()
{
    Values result;char path[PATH_LEN];
    snprintf(path,sizeof(path),"%s/setting/spell_var.txt",CGameWorld::GetInstance().GetConfigPath());
    CTabFile table;if(!table.Init(path,2))return result;
    for(int row=0;row<table.GetRowCount();++row)
    {
        int id=0,level=0,rune=0;
        if(!table.ReadData("ID",row,id) || id<=0 || !table.ReadData("Level",row,level) || level<0
            || !table.ReadData("RuneSlotID",row,rune) || rune<0)continue;
        for(int column=1;column<=12;++column)
        {
            char variableColumn[32],valueColumn[32],variable[128]={0};
            snprintf(variableColumn,sizeof(variableColumn),"Variable%d",column);
            snprintf(valueColumn,sizeof(valueColumn),"Value%d",column);
            if(!table.ReadData(variableColumn,row,variable,sizeof(variable)) || variable[0]!='X')continue;
            char* end=nullptr;const long slot=std::strtol(variable+1,&end,10);
            if(!end || *end || slot<5 || slot>12)continue;
            int value=0;if(table.ReadData(valueColumn,row,value))result[Key(id,level,rune,static_cast<int>(slot))]=value;
        }
    }
    return result;
}
}
int Extra(int spellID,int level,int rune,int slot)
{
    if(slot<5 || slot>12)return 0;
    // Other gameplay registries use the same process lifetime to avoid
    // querying destroyed static containers during world/role shutdown.
    static const Values* values=new Values(Load());
    const auto found=values->find(Key(spellID,level,rune,slot));
    return found==values->end()?0:found->second;
}
}}
