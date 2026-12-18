// Only the two server-side Scholar formula keys use this transaction. The
// other native Compose recipes retain their existing processing and RNG.
INT32 CItemBag::_WsScholarCompound(INT32 formula)
{
    if(formula!=90649301&&formula!=90649302)return errItemComposeError;
    if(!m_pOwner||m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(m_pOwner->GetLevel()<30)return errRoleLowLevel;
    auto* npc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    if(!npc||!npc->GetNpcData()||npc->GetNpcData()->nTemplateID!=6493)return errNpcNotFound;
    const int allowed=m_pOwner->CanInteract(npc);if(allowed!=errSuccess)return allowed;
    const auto* recipe=CDataManager<COMPOSE_DATA>::GetInstance().GetData(formula);
    const int material=formula==90649301?140001:140002,output=material+1;
    if(!recipe||recipe->m_nItemID!=output||recipe->m_nMoney!=(formula==90649301?50000:150000)||recipe->m_dwDoubleRate||recipe->m_nRequireItemID[0]!=material||recipe->m_nRequireItemCount[0]!=3)return errItemComposeError;
    for(int i=1;i<MAX_COMPOSE_ITEM_COUNT;++i)if(recipe->m_nRequireItemID[i]||recipe->m_nRequireItemCount[i])return errItemComposeError;
    const auto* data=GetItemData(output);
    if(!data||data->m_byDurType!=DURTYPE_STACK||data->m_nDur<1)return errItemUnknown;
    if(GetMoney(MONEYTYPE_02,TRUE)<recipe->m_nMoney)return errItemNotEnoughMoneytype02;
    if(GetItemCount(material,FALSE)<3)return errItemNotEnough;
    if(GetFreeSlots(CONSLOT_DEFAULT)<2)return errItemBagFull;
    INT64 owned=0;for(int container=0;container<CONSLOT_COUNT;++container)for(const auto& pair:m_cons[container])if(pair.first<m_con_sizes[container]&&pair.second->m_pTemplate->m_nTemplateID==output)owned+=pair.second->m_pTemplate->m_byDurType==DURTYPE_STACK?(std::max)(0,pair.second->m_iteminfo.m_nCurDur):1;
    if(data->m_nMaxOwn>0&&owned>=data->m_nMaxOwn)return errItemCannotUse;
    if(INT64(_GetBagWeight())+data->m_nWeight>m_pOwner->GetAttr(catBagWeightLmt))return errItemBagTooHeavy;
    int slot=0;while(slot<m_con_sizes[CONSLOT_DEFAULT]&&GetItem(CONSLOT_DEFAULT,UINT8(slot)))++slot;
    if(slot>=m_con_sizes[CONSLOT_DEFAULT])return errItemBagFull;
    auto& manager=CItemMgr::GetInstance();auto* minted=manager.GenerateItem(data,1);if(!minted)return errItemUnknown;
    if(minted->m_iteminfo.m_byBindType==BINDTYPE_BOP)minted->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
    struct Debit {UINT8 container,slot;Item* item;ItemInfo before;int count;bool changed=false,detached=false;};
    std::vector<Debit> debits;int left=3;
    for(UINT8 container:{UINT8(CONSLOT_DEFAULT),UINT8(CONSLOT_RESOURCE)})for(int index=0;index<m_con_sizes[container]&&left;++index){auto* item=GetItem(container,UINT8(index));if(!item||item->m_pTemplate->m_nTemplateID!=material||item->m_pTemplate->m_byDurType!=DURTYPE_STACK||item->m_iteminfo.m_nCurDur<=0)continue;const int count=(std::min)(left,item->m_iteminfo.m_nCurDur);debits.push_back({container,UINT8(index),item,item->m_iteminfo,count});left-=count;}
    if(left){manager.DestroyItem(minted);return errItemNotEnough;}
    const auto oldMoney=m_moneys[MONEYTYPE_02];const auto oldDaily=m_moneys_daily_used[MONEYTYPE_02],oldWeekly=m_moneys_weekly_used[MONEYTYPE_02];bool charged=false;
    auto rollback=[&](){
        if(charged){m_moneys[MONEYTYPE_02]=oldMoney;m_moneys_daily_used[MONEYTYPE_02]=oldDaily;m_moneys_weekly_used[MONEYTYPE_02]=oldWeekly;
            CCliMessageHandler::GetInstance().DoSendMoneyChange(m_pOwner,MONEYTYPE_02,m_moneys[MONEYTYPE_02],m_moneys_daily_earned[MONEYTYPE_02],m_moneys_daily_used[MONEYTYPE_02],m_moneys_weekly_earned[MONEYTYPE_02],m_moneys_weekly_used[MONEYTYPE_02]);
            CCliMessageHandler::GetInstance().DoDLAddMoney(m_pOwner->GetSessionID(),6493,m_pOwner->GetObjID(),MONEYTYPE_02,recipe->m_nMoney,MONEYLOG_COMPOSE,0);}
        for(auto& debit:debits)if(debit.changed){debit.item->m_iteminfo=debit.before;if(debit.detached)m_cons[debit.container].insert(Container::value_type(debit.slot,debit.item));
            CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,debit.item);
            if(debit.item->m_pTemplate->m_byLog)CCliMessageHandler::GetInstance().DoDLLogItem(m_pOwner->GetObjID(),m_pOwner->GetServerGroup(),debit.item->m_iteminfo.m_llGuid,material,debit.count,ITEMLOG_COMPOSE,ITEMACTION_ADD,0);
            if(debit.item->m_pTemplate->m_byStat)CCliMessageHandler::GetInstance().DoDLStatItem(m_pOwner->GetServerGroup(),material,debit.count,1);}
        manager.DestroyItem(minted);CheckWeight();
    };
    for(auto& debit:debits){int result=errItemUnknown;
        // Full stacks stay alive, with their original GUID, until commit. This
        // lets every normal failure restore the exact original inventory.
        if(debit.count==debit.before.m_nCurDur){result=RemoveItem(debit.container,debit.slot,ITEMLOG_COMPOSE);debit.detached=result==errSuccess;}
        else result=DeleteItemPos(debit.container,debit.slot,INT16(debit.count),ITEMLOG_COMPOSE,6493);
        if(result!=errSuccess){rollback();return result;}debit.changed=true;
    }
    int result=SubMoney(MONEYTYPE_02,recipe->m_nMoney,MONEYLOG_COMPOSE,6493);
    if(result!=errSuccess){rollback();return result;}charged=true;
    result=AddItemToDefaultCon(minted,CONSLOT_DEFAULT,UINT8(slot),ITEMLOG_COMPOSE);
    if(result!=errSuccess){rollback();return result;}
    for(const auto& debit:debits)if(debit.detached&&!manager.DestroyItem(debit.item))CRI("Scholar compound material destroy invariant role=%u formula=%d",m_pOwner->GetObjID(),formula);
    CheckWeight();CCliMessageHandler::GetInstance().DoSendComposeResult(m_pOwner,1,output);CStatistic::GetInstance().OnComposeItem(m_pOwner,data->m_byColor,1);
    return errSuccess;
}
