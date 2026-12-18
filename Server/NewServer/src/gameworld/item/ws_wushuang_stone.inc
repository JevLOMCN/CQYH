// Included by the WP lead's item_bag.cpp. Only the ancient-NPC one-item gold
// exchange uses this member; it cannot spend currency or give arbitrary items.
#include "ws_wushuang_materials.h"
INT32 CItemBag::WsWushuangStone(INT32 price)
{
    if(!m_pOwner||m_pOwner->IsLoading()||m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(m_pOwner->GetLevel()<30)return errRoleLowLevel;
    if(!m_pOwner->GetQuestList().IsQuestCompleted(2008))return errQuestNotCompletePreQuest;
    if(price<=0||price>MAX_MONEY||price!=cqyh::wushuang_materials::StonePrice())return errItemCannotUse;
    auto* npc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    if(!npc||!npc->GetNpcData()||npc->GetNpcData()->nTemplateID!=9674||m_pOwner->GetSceneTempID()!=147||npc->GetScene()!=m_pOwner->GetScene())return errNpcNotFound;
    const int allowed=m_pOwner->CanInteract(npc);if(allowed!=errSuccess)return allowed;
    const auto* data=GetItemData(140205);if(!data||data->m_byDurType!=DURTYPE_STACK||data->m_nDur<1)return errItemUnknown;
    if(GetMoney(MONEYTYPE_02,TRUE)<price)return errItemNotEnoughMoneytype02;
    if(!GetFreeSlots(CONSLOT_DEFAULT))return errItemBagFull;
    INT64 owned=0;for(int container=0;container<CONSLOT_COUNT;++container)for(const auto& pair:m_cons[container])if(pair.first<m_con_sizes[container]&&pair.second->m_pTemplate->m_nTemplateID==140205)owned+=pair.second->m_pTemplate->m_byDurType==DURTYPE_STACK?(std::max)(0,pair.second->m_iteminfo.m_nCurDur):1;
    if(data->m_nMaxOwn>0&&owned>=data->m_nMaxOwn)return errItemCannotUse;
    if(INT64(_GetBagWeight())+data->m_nWeight>m_pOwner->GetAttr(catBagWeightLmt))return errItemBagTooHeavy;
    int slot=0;while(slot<m_con_sizes[CONSLOT_DEFAULT]&&GetItem(CONSLOT_DEFAULT,UINT8(slot)))++slot;if(slot>=m_con_sizes[CONSLOT_DEFAULT])return errItemBagFull;
    auto& manager=CItemMgr::GetInstance();Item* minted=manager.GenerateItem(data,1);if(!minted)return errItemUnknown;
    if(minted->m_iteminfo.m_byBindType==BINDTYPE_BOP)minted->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
    const auto oldMoney=m_moneys[MONEYTYPE_02];const auto oldDaily=m_moneys_daily_used[MONEYTYPE_02],oldWeekly=m_moneys_weekly_used[MONEYTYPE_02];
    int result=SubMoney(MONEYTYPE_02,price,MONEYLOG_COMPOSE,9674);if(result!=errSuccess){manager.DestroyItem(minted);return result;}
    result=AddItemToDefaultCon(minted,CONSLOT_DEFAULT,UINT8(slot),ITEMLOG_COMPOSE);
    if(result!=errSuccess){
        // Restore the exact wallet/counters rather than using AddMoney, which
        // could apply FCM or earning caps to what is a reversal of this debit.
        m_moneys[MONEYTYPE_02]=oldMoney;m_moneys_daily_used[MONEYTYPE_02]=oldDaily;m_moneys_weekly_used[MONEYTYPE_02]=oldWeekly;
        CCliMessageHandler::GetInstance().DoSendMoneyChange(m_pOwner,MONEYTYPE_02,m_moneys[MONEYTYPE_02],m_moneys_daily_earned[MONEYTYPE_02],m_moneys_daily_used[MONEYTYPE_02],m_moneys_weekly_earned[MONEYTYPE_02],m_moneys_weekly_used[MONEYTYPE_02]);
        CCliMessageHandler::GetInstance().DoDLAddMoney(m_pOwner->GetSessionID(),9674,m_pOwner->GetObjID(),MONEYTYPE_02,price,MONEYLOG_COMPOSE,0);manager.DestroyItem(minted);return result;
    }
    CheckWeight();return errSuccess;
}
