#include "stdafx.h"
#include "ws_tianshi_npc.h"
#include "ws_appearance_runtime.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "quest_list.h"
#include "quest_data.h"
#include "quest_reward_data.h"
#include "item_data.h"
#include "item_bag.h"
#include "message_handler.h"
#include "game_world.h"
#include "scene.h"
#include <map>
#include <string>
#include <cstring>
#include "ws_tianshi_quest_text.generated.h"

namespace cqyh { namespace tianshi { namespace {
constexpr int FirstQuest=2020,LastQuest=2029,AcceptBase=941000,CompleteBase=942000,HelpOption=943000;
// Dedicated projection slot. Does not expose the legacy server variable50.
constexpr int FlagsSlot=2030,AwakeningOpen=0x20;
// Current EROLE_VARIABLE_FLAG ordinal20 = WingsEnabled (mask0x00100000).
// This is the client RoleVariable50 projection, never ActorAttribute50.
constexpr int WingsOpen=1<<20;
struct Bound {CRole* owner{};unsigned session{},next{};int sent=-1;};
auto& owners=*new std::map<unsigned,Bound>();
int Map(int npc){return npc==8231||npc==8237?102:npc==8228?50:0;}
int Guard(CRole* role,CNpc* npc){if(!role||!Handles(npc))return errNpcNotFound;if(!role->GetScene()||role->GetScene()!=npc->GetScene()||role->GetSceneTempID()!=Map(npc->GetNpcData()->nTemplateID))return errQuestZone;return role->CanInteract(npc);}
const char* Utf8(const char8_t* text){return reinterpret_cast<const char*>(text);}
void Option(std::string& out,int option,const std::string& title){out+="<#SO:"+std::to_string(option)+">"+title+"<#SO/>";}
void Description(std::string& out,int quest){for(const auto& row:QuestTexts)if(row.id==quest){out+="<#D>"+std::string(Utf8(row.description))+"<#D/>";return;}}
int CompleteOption(int id,int choice){return CompleteBase+(id-FirstQuest)*MAX_SELECTABLE_REWARD_COUNT+choice;}
bool Evidence(CRole* role){return role&&std::strncmp(role->GetUserName(),"wsflow_",7)==0;}
}
bool Handles(CNpc* npc){return npc&&npc->GetNpcData()&&Map(npc->GetNpcData()->nTemplateID)!=0;}
void Tick(CRole* role){
    if(!role||role->IsLoading()||!role->GetScene())return;
    auto& state=owners[role->GetObjID()];if(state.owner!=role||state.session!=role->GetSessionID())state={role,role->GetSessionID(),0,-1};
    const unsigned now=CGameWorld::GetInstance().GetGameTick();if(now<state.next)return;state.next=now+1000;
    const int before=role->GetVariable(FlagsSlot);
    int flags=cqyh::appearance::WingFeatureEnabled()?(before|WingsOpen):(before&~WingsOpen);
    if(role->GetQuestList().IsQuestCompleted(2022))flags|=AwakeningOpen;
    // Slot2030 is exported as a complete client RoleVariable50 word. Preserve
    // all other bits and publish Wing bit20 from the very same native392 policy.
    if(flags!=before){role->SetVariable(FlagsSlot,flags);state.sent=flags;}
    else if(state.sent!=flags){CCliMessageHandler::GetInstance().DoUpdateRoleVariable(role,FlagsSlot);state.sent=flags;}
}
void Forget(CRole* role){if(!role)return;auto found=owners.find(role->GetObjID());if(found!=owners.end()&&found->second.owner==role)owners.erase(found);}
bool Interact(CRole* role,CNpc* npc){
    const int allowed=Guard(role,npc);if(allowed!=errSuccess){if(role)role->ErrorCodeNotify(allowed,0,0);return role!=nullptr;}
    Tick(role);const int templateID=npc->GetNpcData()->nTemplateID;
    std::string text="<#Dft>";auto& quests=role->GetQuestList();bool offered=false;
    for(int id=FirstQuest;id<=LastQuest;++id){
        const auto* data=CDataManager<QUEST_DATA>::GetInstance().GetData(id);if(!data||quests.IsQuestCompleted(id))continue;
        const bool accepted=quests.GetAcceptedQuest(id)!=nullptr;
        if(accepted&&data->nFinishNpc==templateID){
            Description(text,id);const auto& reward=data->stRewardData;
            if(reward.bNeedSelectAward){
                for(int i=0;i<MAX_SELECTABLE_REWARD_COUNT;++i){const auto* item=GetItemData(reward.vecSelectableAwardItemID[i]);if(!item||!(item->m_byRequireClass&(1<<role->GetClass())))continue;
                    Option(text,CompleteOption(id,i),std::string(Utf8(u8"交付"))+data->szName+Utf8(u8"：领取")+item->m_szName);offered=true;}
            }else{Option(text,CompleteOption(id,0),std::string(Utf8(u8"交付任务："))+data->szName);offered=true;}
        }else if(!accepted&&(data->nStartNpcID==templateID||(id==2020&&templateID==8237))&&quests.CanAccept(data,qatNpc,static_cast<INT32>(npc->GetObjID()))==errSuccess){
            Description(text,id);Option(text,AcceptBase+id-FirstQuest,std::string(Utf8(u8"接取任务："))+data->szName);offered=true;
        }
    }
    if(templateID==8237&&!quests.IsQuestCompleted(2021)&&!quests.GetAcceptedQuest(2021))text+=Utf8(u8"<#D>修习觉醒之道，先与白日门城的<#N:8231,102>女武师<#N/>交谈，接取天命觉醒（一）。<#D/>");
    if(!offered&&role->GetLevel()<38)text+=Utf8(u8"<#D>达到38级后，可按天命觉醒任务的指引修习觉醒之道。<#D/>");
    Option(text,HelpOption,Utf8(u8"觉醒修习说明"));
    return CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),text.c_str())!=FALSE;
}
bool Select(CRole* role,CNpc* npc,int option,int& result){
    int id=0,choice=0;bool complete=false;
    if(option>=AcceptBase&&option<AcceptBase+10)id=FirstQuest+option-AcceptBase;
    else if(option>=CompleteBase&&option<CompleteBase+10*MAX_SELECTABLE_REWARD_COUNT){const int value=option-CompleteBase;id=FirstQuest+value/MAX_SELECTABLE_REWARD_COUNT;choice=value%MAX_SELECTABLE_REWARD_COUNT;complete=true;}
    else if(option!=HelpOption)return false;
    result=Guard(role,npc);if(result!=errSuccess)return true;
    if(option==HelpOption){
        const auto* text=Utf8(u8"<#D>38级起可从白日门城女武师与天师处探寻觉醒之道。天命觉醒（一）可选择天命之卷；按任务说明合成觉醒的天命之卷后，交付天命觉醒（二）开启觉醒技能修习。<#D/><#D>之后在石原废墟消灭3只沙虫，再按任务交付100张觉醒书页，领取适合自身职业的40级觉醒技能书。43级和50级后，可继续按女武师与苍月岛武尊的任务指引修习。任务材料、奖励和职业条件以当前任务为准。<#D/>");
        CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),text);result=errSuccess;return true;
    }
    const auto* data=CDataManager<QUEST_DATA>::GetInstance().GetData(id);if(!data){result=errQuestUnknownError;return true;}
    auto& quests=role->GetQuestList();const int current=npc->GetNpcData()->nTemplateID;
    if(complete){
        if(data->nFinishNpc!=current||(!data->stRewardData.bNeedSelectAward&&choice!=0)){result=errQuestZone;return true;}
        result=quests.CanComplete(id);if(result==errSuccess)result=quests.Complete(id,choice);
    }else{
        if(data->nStartNpcID!=current&&!(id==2020&&current==8237&&data->nStartNpcID==0)){result=errQuestZone;return true;}
        result=quests.CanAccept(data,qatNpc,static_cast<INT32>(npc->GetObjID()));if(result==errSuccess)result=quests.Accept(id);
    }
    if(result==errSuccess){if(complete)CCliMessageHandler::GetInstance().DoDLCompleteQuest(role,id);owners.erase(role->GetObjID());Tick(role);CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);}
    if(Evidence(role))INF("WS tianshi NPC owner=%u template=%d quest=%d complete=%d choice=%d result=%d",role->GetObjID(),current,id,int(complete),choice,result);
    Interact(role,npc);return true;
}
}}
