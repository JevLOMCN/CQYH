#pragma once
#include <fstream>
#include "chat_def.h"
#include "message_handler.h"
#include "ws_cut_pill.h"
#include "ws_boss_rewards.h"
#include "equipment_extra.h"
namespace cqyh::monster_cut {
// Server role variables (not client-writable UI settings). 1900..1907 are rune counters.
inline constexpr int Slot=1919, Cap=100;
static_assert(Slot<MAX_ROLE_VARIABLE_COUNT);
inline int Points(int raw){return raw>=0 && raw<=Cap?raw:0;}
inline int Chance3(int level){return 1000+50*(level<1?1:level>100?100:level);}
inline int Gain(int previous,int level,int roll){
    if(previous<0||previous>=Cap)return 0;
    const int threshold=Chance3(level);
    const int grant=roll<threshold?3:roll<threshold+3000?2:1;
    return (std::min)(Cap-previous,grant);
}
#ifndef _ROBOT
inline bool Monster(CNpc* n){
    const auto* d=n?n->GetNpcData():nullptr;
    return d&&d->bProfit&&!d->bNeverBeHit&&!d->bInvincible&&!n->IsPet()&&!n->GetPetType()&&
        !n->IsSummoned()&&!n->GetHostID()&&n->GetQuality()>=nqNormal1&&n->GetQuality()<=nqBoss;
}
inline void Award(CNpc* n){
    if(!Monster(n)||n->GetQuality()!=nqBoss)return;
    auto& world=CGameWorld::GetInstance();
    const auto exclusive=n->GetExclusiveOwnerID();
    if(!exclusive && (!n->GetDropOwnerID() || world.GetGameFrame()-n->GetLastHurtFrame()>=CONVERT_TIME(g_GWConfig.nLastHurtResetTime)))return;
    auto* who=world.FindValidCharacter(exclusive?exclusive:n->GetDropOwnerID());
    if(!who||who->GetScene()!=n->GetScene())return;
    if(who->GetHostID())who=world.FindValidCharacter(who->GetHostID());
    if(!who||who->GetObjType()!=otRole||who->GetScene()!=n->GetScene())return;
    auto* role=static_cast<CRole*>(who);
    const int before=role->GetVariable(Slot);
    if(before<0||before>Cap)return;
    if(before==Cap){
        role->Say(role->GetObjID(),cltTvShow,reinterpret_cast<const char*>(u8"切割已经到达上限。"));
        return;
    }
    const bool random=boss_rewards::RandomCut(n->GetNpcData()->nTemplateID,n->GetScene()->GetSceneTempID());
    const int add=random?Gain(before,n->GetLevel(),g_Random(0,10000)):1;
    role->SetVariable(Slot,before+add);
    CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);
    char notice[256]{};
    snprintf(notice,sizeof(notice),reinterpret_cast<const char*>(u8"击杀BOSS【%s】得到永久切割【%d】点。"),n->GetName(),add);
    role->Say(role->GetObjID(),cltTvShow,notice);
}
inline bool Visible(){
    static INT64 next=-1;
    static bool show=true;
    const INT64 now=CGameWorld::GetInstance().GetGameFrame();
    if(now>=next){
        next=now+GAME_FPS*2;
        char path[1024]{};
        snprintf(path,sizeof(path),"%s/setting/ws_monster_cut_display.txt",CGameWorld::GetInstance().GetConfigPath());
        std::ifstream in(path);
        int mode=0;
        if(in>>mode && (mode==0||mode==1))show=mode==1;
    }
    return show;
}
inline int Extra(CCharacter* source,CCharacter* target,int delta,int hp){
    if(!source||source->GetObjType()!=otRole||target->GetObjType()!=otNpc||delta>=0||hp<=0||
       delta<=-hp||source->GetScene()!=target->GetScene())return 0;
    auto* role=static_cast<CRole*>(source);
    const int cut=Points(role->GetVariable(Slot))+cut_pill::Extra(role->GetVariable(cut_pill::Slot))+cqyh::equipment_extra::Value(role,91);
    if(!cut||!Monster(static_cast<CNpc*>(target)))return 0;
    return (std::min)(cut,hp+delta);
}
inline void Show(CRole* role,UINT32 target,int actual){
    if(actual<=0||!Visible())return;
    char text[32]{};
    snprintf(text,sizeof(text),reinterpret_cast<const char*>(u8"切割-%d"),actual);
    // Private server-only text; no new opcode or additional damage packet.
    CCliMessageHandler::GetInstance().DoChatMessage(role->GetSessionID(),"",CHAT_SYSTEM_ID,target,cltNormal,text,static_cast<INT32>(strlen(text)+1));
}
#endif
}
