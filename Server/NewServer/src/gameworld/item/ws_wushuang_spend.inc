// World-thread two-material commit. Validate both inventories before mutating.
INT32 CItemBag::WsWushuangSpend(INT32 firstItem,INT32 firstCount,INT32 secondItem,INT32 secondCount){
 if(!m_pOwner||m_pOwner->IsLoading()||m_pOwner->IsDead())return errItemCannotUse;
 if(firstItem<=0||firstCount<=0||firstCount>32767||secondCount<0||secondCount>32767||
    (secondCount&&!secondItem)||(secondItem&&secondCount<=0)||firstItem==secondItem)return errItemCannotUse;
 if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
 if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
 struct Take{Item* item;UINT8 container,slot;int quantity,before;bool stack;};std::vector<Take> plan;
 const int ids[2]={firstItem,secondItem},counts[2]={firstCount,secondCount};
 for(int n=0;n<2;++n){if(!ids[n])continue;const auto* definition=GetItemData(ids[n]);if(!definition)return errItemCannotUse;
  const bool stack=definition->m_byDurType==DURTYPE_STACK;int left=counts[n];
  for(UINT8 c:{static_cast<UINT8>(CONSLOT_DEFAULT),static_cast<UINT8>(CONSLOT_RESOURCE)})for(const auto& at:m_cons[c]){
   Item* item=at.second;if(!item||!item->m_pTemplate||at.first>=m_con_sizes[c]||item->m_pTemplate->m_nTemplateID!=ids[n]||left<=0)continue;
   const int before=item->m_iteminfo.m_nCurDur,available=stack?before:1;if(available<=0)continue;
   const int quantity=(std::min)(left,available);plan.push_back({item,c,at.first,quantity,before,stack});left-=quantity;
  }
  if(left)return errItemNotEnough;
 }
 // No event callbacks, allocation or fallible resource operation between these
 // prechecks and committing every quantity. Native notification follows commit.
 for(const auto& t:plan)if(t.stack)t.item->m_iteminfo.m_nCurDur=t.before-t.quantity;
 for(const auto& t:plan){const bool empty=!t.stack||t.item->m_iteminfo.m_nCurDur==0;
  if(empty){m_cons[t.container].erase(t.slot);CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner,t.container,t.slot);}
  else CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,t.item);
  if(t.item->m_pTemplate->m_byLog)CCliMessageHandler::GetInstance().DoDLLogItem(m_pOwner->GetObjID(),m_pOwner->GetServerGroup(),t.item->m_iteminfo.m_llGuid,t.item->m_pTemplate->m_nTemplateID,t.quantity,ITEMLOG_USE_ITEM,empty?ITEMACTION_DEL:ITEMACTION_DEC,0);
  if(t.item->m_pTemplate->m_byStat)CCliMessageHandler::GetInstance().DoDLStatItem(m_pOwner->GetServerGroup(),t.item->m_pTemplate->m_nTemplateID,t.quantity,0);
  if(empty){const BOOL destroyed=CItemMgr::GetInstance().DestroyItem(t.item);LOG_CHECK_ERROR(destroyed);}
 }
 CheckWeight();return errSuccess;
}
