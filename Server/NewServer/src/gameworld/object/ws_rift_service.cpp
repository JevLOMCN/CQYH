#include "stdafx.h"
#include "activity_reward_data.h"
#include "spell_bullet.h"
#include "spell_config.h"
#include "drop_generator.h"
#include "ws_rift_service.h"
#include "ws_legend.h"
#include "ws_npc_dialog.h"
#include "level_data.h"
#include "ws_appearance_runtime.h"
#include "ws_rift_appraisal.h"
#include "ws_rift_basic.h"
#include "game_world.h"
#include "team.h"
#include "title.h"
#include "gs_guild.h"
#include "guild_mgr.h"
#include "aura_instance.h"
#include "scene_file_mgr.h"
#include "dungeon_data.h"
#include "id_def.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "scene.h"
#include "item_bag.h"
#include "item_mgr.h"
#include "trade.h"
#include "message_handler.h"
#include "quest_data.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <map>
#include <set>
#include <vector>
#include <algorithm>

#include "ws_brother.inc"
namespace cqyh::rift {
namespace {
const char* Text(const char8_t* text) { return reinterpret_cast<const char*>(text); }
bool Here(CRole* role, CNpc* npc, int id)
{
    return role && npc && npc->GetNpcData() && npc->GetNpcData()->nTemplateID == id &&
        role->GetScene() && npc->GetScene() == role->GetScene() &&
        role->GetScene()->GetSceneTempID() == Lobby;
}
void Say(CRole* role, CNpc* npc, const char8_t* text)
{
    CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),Text(text));
}
constexpr int StonesPerPage = 3;
constexpr int Scout=6242,TravelOption=901940,ActivityOption=901941;
bool AtScout(CRole* role,CNpc* npc){
 if(!role||!npc||!npc->GetNpcData()||npc->GetNpcData()->nTemplateID!=Scout||
    !role->GetScene()||role->GetScene()!=npc->GetScene())return false;
 const auto map=role->GetScene()->GetSceneTempID();
 return map==147||map==143||map==102;
}
constexpr int DailyKey = 901920, WeeklyPrize = 901921, AppraiserClaim = 901922, DailySelect = 901930;
void AddRiftServices(CRole*,std::string&);
constexpr int AppraisalPageBase = 901800;
constexpr int EntrancePageBase = 901900;
constexpr int StonePageCount = (SlotLimit + StonesPerPage - 1) / StonesPerPage;

void AppendPageNavigation(std::string& dialog, int base, int page, int pages)
{
    char link[96]{};
    if (page > 0) {
        snprintf(link, sizeof(link), Text(u8"<#SO:%d>上一页<#SO/>"), base + page - 1);
        dialog += link;
    }
    if (page + 1 < pages) {
        snprintf(link, sizeof(link), Text(u8"<#SO:%d>下一页<#SO/>"), base + page + 1);
        dialog += link;
    }
}

const char* AppraisalText(CRole* role, std::string& storage, int requestedPage)
{
    storage = Text(u8"<#Dft>【无相秘境】我可以鉴定普通背包内的无相钥石。每次消耗一枚钥石，产物继承绑定状态，请预留一个空格。\n");
    AddRiftServices(role,storage);
    std::vector<std::pair<int,int>> stones;
    for (int slot=0;slot<SlotLimit;++slot) {
        const auto* item=role->GetItemBag()->GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(slot));
        if (!item || !item->m_pTemplate || item->m_pTemplate->m_byType!=ITEMTYPE_QUEST) continue;
        if (const auto* recipe=AppraisalRecipe(item->m_pTemplate->m_nTemplateID))
            stones.emplace_back(slot,recipe->level);
    }
    if (stones.empty()) {
        storage += Text(u8"普通背包中没有可鉴定的无相钥石。");
        return storage.c_str();
    }
    const int count = static_cast<int>(stones.size());
    const int pages = (count + StonesPerPage - 1) / StonesPerPage;
    const int page = std::clamp(requestedPage, 0, pages - 1);
    for (int i = page * StonesPerPage; i < (std::min)(count,(page + 1) * StonesPerPage); ++i) {
        const auto [slot,level] = stones[i];
        char option[160]{};
        snprintf(option,sizeof(option),Text(u8"<#SO:%d>鉴定背包第%d格（%d级钥石）<#SO/>"),OptionBase+slot,slot+1,level);
        storage += option;
    }
    AppendPageNavigation(storage, AppraisalPageBase, page, pages);
    return storage.c_str();
}
int Appraise(CRole* role, int option)
{
    if (role->GetState()!=rsPlaying || role->IsDead()) return errItemRoleDead;
    if (role->GetLevel()<30 || role->IsCasting()) return errItemCannotUse;
    if (role->IsFreeMode()) return errFreeMode;
    if (role->GetMoveState()==CMS_STALL) return errItemStall;
    if (role->GetTrade()->IsTrading()) return errItemTrading;
    if (!CDataManager<QUEST_DATA>::GetInstance().GetData(AppraisalQuest)) return errItemCannotUse;
    auto& bag=*role->GetItemBag();
    const auto slot=static_cast<UINT8>(option-OptionBase);
    const auto* input=bag.GetItem(CONSLOT_DEFAULT,slot);
    if (!input || !input->m_pTemplate || input->m_pTemplate->m_byType!=ITEMTYPE_QUEST)
        return errItemInvalidPos;
    const auto* recipe=AppraisalRecipe(input->m_pTemplate->m_nTemplateID);
    if (!recipe) return errItemCannotUse;
    if (!bag.GetFreeSlots(CONSLOT_DEFAULT)) return errItemBagFull;
    auto& items=CItemMgr::GetInstance();
    Item* output=items.GenerateItem(recipe->output,1);
    if (!output) return errItemUnknown;
    if (!output->m_pTemplate || output->m_pTemplate->m_byType!=ITEMTYPE_QUEST ||
        output->m_pTemplate->m_byDurType==DURTYPE_STACK) {
        items.DestroyItem(output); return errItemUnknown;
    }
    output->m_iteminfo.m_byBindType=input->m_iteminfo.m_byBindType;
    const int added=bag.AddItem(output,ITEMLOG_IDENTIFY,Appraiser);
    if (added!=errSuccess) { items.DestroyItem(output); return added; }
    const int consumed=bag.DeleteItemPos(CONSLOT_DEFAULT,slot,1,ITEMLOG_IDENTIFY,Appraiser);
    if (consumed!=errSuccess) {
        LOG_CHECK_ERROR(bag.DeleteItemPos(CONSLOT_DEFAULT,output->m_iteminfo.m_byItemSlot,1,
            ITEMLOG_IDENTIFY,Appraiser)==errSuccess);
        return consumed;
    }
    // A world-thread transaction, with native inventory and saved role state.
    if (!role->GetVariable(AppraisalProgress)) role->SetVariable(AppraisalProgress,1);
    LOG_CHECK_ERROR(CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE));
    return errSuccess;
}
}

namespace guild_beast {void Died(CNpc*,CRole*);void Tick(CScene*);}
namespace guild_week {void Record(CRole*,int);void Died(CNpc*,CRole*);}
#include "ws_rift_host.inc"
#include "ws_guild_week.inc"
#include "ws_guild_beast.inc"
#include "ws_guild_home.inc"
#include "ws_legend_npc.inc"

const char* InteractionText(CRole* role, CNpc* npc, std::string& storage)
{
    if(auto* root=sabac_event::Dialog(role,npc,storage))return root;
    if(auto* root=tomb::Dialog(role,npc,storage))return root;
    if(auto* root=gathering::Dialog(role,npc))return root;
    if(auto* root=cqyh::brother::Dialog(role,npc,storage))return root;
    if(auto* root=guild_home::Dialog(role,npc,storage))return root;
    if(auto* root=guild_beast::Dialog(role,npc,storage))return root;
    if(auto* root=guild_week::Dialog(role,npc,storage))return root;
    if(auto* root=guild_events::Dialog(role,npc,storage))return root;
    if(auto* root=wing_trial::Root(role,npc,storage))return root;
    if(Scholar::Here(role,npc))return Scholar::Open(role,storage);
    if(AtScout(role,npc))
        return Text(u8"<#Dft>无相之境是秘境的入口。30级起可前往寻找熄焰恶魔，鉴定钥石并在秘境大门挑战。<#SO:901940>前往无相之境<#SO/><#SO:901941>领取90点活跃酬勤礼盒<#SO/>");
    if(const auto* text=EntranceText(role,npc,storage))return text;
    if (!Here(role,npc,Appraiser)) return nullptr;
    return AppraisalText(role,storage,0);
}

bool SelectOption(CRole* role, CNpc* npc, int option, int& result)
{
    if(sabac_event::Select(role,npc,option,result))return true;
    if(tomb::Select(role,npc,option,result))return true;
    if(gathering::Select(role,npc,option,result))return true;
    if(cqyh::brother::Select(role,npc,option,result))return true;
    if(guild_home::Select(role,npc,option,result))return true;
    if(guild_beast::Select(role,npc,option,result))return true;
    if(guild_week::Select(role,npc,option,result))return true;
    if(guild_events::Select(role,npc,option,result))return true;
    if(wing_trial::Select(role,npc,option,result))return true;
    if(option>=870000&&option<874000){result=Scholar::Select(role,npc,option);return true;}
    if(option==TravelOption||option==ActivityOption){
        if(!AtScout(role,npc)&&!(option==ActivityOption&&Here(role,npc,Appraiser))){
            result=errNpcNotFound;return true;
        }
        result=role->CanInteract(npc);if(result!=errSuccess)return true;
        if(!ReadyForEntry(role)){result=errItemCannotUse;return true;}
        if(option==TravelOption){
            if(role->GetLevel()<30){Say(role,npc,u8"达到30级后我再送你前往无相之境。");return true;}
            if(!CGameWorld::GetInstance().JumpTo(role,Lobby,0,129343*POINT_PER_CM,37310*POINT_PER_CM,
                    3872*POINT_PER_CM,role->GetFaceDirection()))
                Say(role,npc,u8"暂时无法传送至无相之境。");
        }else{
            const auto* data=CDataManager<ACTIVITY_REWARD_DATA>::GetInstance().GetData(1);
            if(!data||data->nRewardItemID!=140101||data->nRewardItemCount!=1||data->nActivityValue!=90){
                result=errItemCannotUse;return true;
            }
            if(role->GetActivityRewardByIndex(1)){Say(role,npc,u8"今日已领取过该档活跃奖励。");return true;}
            if(role->GetActivity()<data->nActivityValue){Say(role,npc,u8"今日活跃度尚未达到90点。");return true;}
            result=role->GetItemBag()->AddItem(data->nRewardItemID,1,ITEMLOG_ACTIVITY_REWARD,0,FALSE);
            if(result!=errSuccess)return true;
            role->AddActivityReward(1);
            CCliMessageHandler::GetInstance().DoActivityReward(role,1);
            LOG_CHECK_ERROR(CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE));
            Say(role,npc,u8"已领取酬勤礼盒，打开后可获得副本入场券。");
        }
        return true;
    }
    if(((option>=Market&&option<BuyBase+5)||(option>TokenStart&&option<=TokenEnd))&&(Here(role,npc,Appraiser)||
        (AtExit(role,npc)&&role->GetScene()->GetSceneTempID()!=Lobby&&instances.at(Instance(role->GetScene())).complete&&
         !Has(instances.at(Instance(role->GetScene())),11011)))){
        result=role->CanInteract(npc);
        if(result==errSuccess)result=Shop(role,npc,option);
        return true;
    }
    if(option>=902000&&option<=902160){
        if(!Here(role,npc,Appraiser)&&!AtExit(role,npc)){result=errNpcNotFound;return true;}
        result=role->CanInteract(npc);if(result!=errSuccess)return true;
        if(option==902160){
            std::string menu;
            if(auto* text=InteractionText(role,npc,menu))CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),text);
        }else ShowBoard(role,npc,option);
        return true;
    }
    if (EntranceOption(role,npc,option,result))return true;
    const bool page = option >= AppraisalPageBase && option < AppraisalPageBase + StonePageCount;
    const bool reward=option==DailyKey||option==WeeklyPrize||option==AppraiserClaim||
                      (option>=DailySelect&&option<DailySelect+8);
    if (!IsAppraisal(option) && !page && !reward) return false;
    if (!Here(role,npc,Appraiser)) { result=errNpcNotFound; return true; }
    result=role->CanInteract(npc);
    if (result!=errSuccess) return true;
    if (reward) {
        result=ServiceReward(role,npc,option);
        return true;
    }
    if (page) {
        std::string dialog;
        CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),AppraisalText(role,dialog,option-AppraisalPageBase));
        return true;
    }
    result=Appraise(role,option);
    if (result==errSuccess) Say(role,npc,u8"鉴定成功，无相钥石已放入背包。可在秘境大门查看地图、品质和词缀，开启无相秘境。");
    return true;
}
}
