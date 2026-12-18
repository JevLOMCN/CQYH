// Included by item_bag.cpp: no additional build target or persistent layout.
INT32 CItemBag::WsWeaponCraft(INT32 operation,UINT8 container,UINT8 slot,INT32 hole,INT32 color)
{
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(container!=CONSLOT_DEFAULT||!_CheckValidItemPos(container,slot))return errItemInvalidPos;
    Item* equip=GetItem(container,slot);if(!equip)return errItemNotFound;
    const auto rule=cqyh::weapon_craft::Find(equip->m_iteminfo.m_nTemplateID);
    if(!rule.tier||equip->m_pTemplate->m_byType!=ITEMTYPE_EQUIP||equip->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_WEAPON)return errItemCannotUse;
    if(m_pOwner->GetVIPLevel()<vlLevel2){
        CNpc* npc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());if(!npc)return errNpcNotFound;
        int result=m_pOwner->CanInteract(npc);if(result!=errSuccess)return result;
        if(!npc->GetNpcData()->bInteractSoul)return errNpcNoSuchFunction;
    }
    int colors[3]{};int count=0;
    for(int i=0;i<3;++i){colors[i]=(equip->m_iteminfo.m_dwSocketCombination>>(8*i))&255;if(colors[i])++count;}
    int material=91115,cost=0;
    if(operation==95){
        if(count>=3)return errItemCannotUse;
        for(int i=0;i<3;++i)if((i<count)!=(colors[i]!=0))return errItemCannotUse;
        hole=count;color=SOCKET_YELLOW;cost=cqyh::weapon_craft::SocketCost(rule.tier,hole);
    }else if(operation==96){
        if(hole<0||hole>=3||!colors[hole]||color<1||color>8)return errItemInvalidPos;
        if(equip->m_iteminfo.m_nSoulID[hole])return errItemAlreadySocketed;
        // Reference eight-colour matrix; third socket considers both others.
        static const int matrix[9][9]={{0},{0,110,25,70,135,55,135,135,135},{0,10,10,10,10,10,10,10,10},{0,60,15,70,85,45,85,85,85},{0,160,50,120,235,75,235,235,235},{0,40,10,40,35,35,35,35,35},{0,160,50,120,235,75,235,235,235},{0,125,30,80,155,65,155,155,155},{0,160,50,120,235,75,235,235,235}};
        int base=count==1?(color==2?5:matrix[color][2]):0;
        for(int i=0;i<3&&count>1;++i)if(i!=hole&&colors[i]){if(colors[i]>8)return errItemCannotUse;base=(std::max)(base,matrix[color][colors[i]]);}
        cost=base*rule.tier;material=91116;
    }else return errItemCannotUse;
    if(cost<=0||cost>32767)return errItemCannotUse;
    if(GetItemCount(material)<cost)return errItemRuneNotEnoughMaterial;
    int result=DeleteItemId(material,static_cast<INT16>(cost),ITEMLOG_EQUIP_ADD_SOCKET,FALSE,0);if(result!=errSuccess)return result;
    equip->m_iteminfo.m_dwSocketCombination&=~(0xffu<<(8*hole));
    equip->m_iteminfo.m_dwSocketCombination|=static_cast<UINT32>(color)<<(8*hole);
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,equip);
    return errSuccess;
}

INT32 CItemBag::WsRuneInherit(UINT8 sc,UINT8 ss,UINT8 tc,UINT8 ts)
{
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(sc!=CONSLOT_DEFAULT||tc!=CONSLOT_DEFAULT||ss==ts||!_CheckValidItemPos(sc,ss)||!_CheckValidItemPos(tc,ts))return errItemInvalidPos;
    Item* source=GetItem(sc,ss);Item* target=GetItem(tc,ts);if(!source||!target)return errItemNotFound;
    if(source->m_pTemplate->m_byType!=ITEMTYPE_EQUIP||source->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_WEAPON||target->m_pTemplate->m_byType!=ITEMTYPE_EQUIP||target->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_WEAPON)return errItemUnsatisfied;
    const auto* sourceEquip=static_cast<const EQUIP_DATA*>(source->m_pTemplate);
    const auto* targetEquip=static_cast<const EQUIP_DATA*>(target->m_pTemplate);
    const int cls=m_pOwner->GetClass();
    if(!WsRuneWeaponSupport::Allows(source->m_iteminfo.m_nTemplateID,cls,sourceEquip->m_byRequireClass,sourceEquip->m_dwSecondRuneCostMax)||!WsRuneWeaponSupport::Allows(target->m_iteminfo.m_nTemplateID,cls,targetEquip->m_byRequireClass,targetEquip->m_dwSecondRuneCostMax))return errItemUnsatisfied;
    const auto* price=WsRuneTransferCosts::Find(target->m_iteminfo.m_nTemplateID);
    if(!price||price->cls!=cls)return errItemCannotUse;
    if(m_pOwner->GetVIPLevel()<vlLevel2){
        CNpc* npc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());if(!npc)return errNpcNotFound;
        int result=m_pOwner->CanInteract(npc);if(result!=errSuccess)return result;
        if(!npc->GetNpcData()->bInteractRune)return errNpcNoSuchFunction;
    }
    if(!source->m_iteminfo.m_wRune[0]||!source->m_iteminfo.m_wRune[1]||!target->m_iteminfo.m_wRune[0]||!target->m_iteminfo.m_wRune[1])return errItemCannotUse;
    const auto* r0=CDataManager<RUNE_DATA>::GetInstance().GetData(source->m_iteminfo.m_wRune[0]);
    const auto* r1=CDataManager<RUNE_DATA>::GetInstance().GetData(source->m_iteminfo.m_wRune[1]);
    if(!r0||!r1||r0->nClass!=cls||r1->nClass!=cls||r0->nSpellID==r1->nSpellID)return errItemCannotUse;
    const int stones=price->count,gold=price->gold;
    if(GetMoney(MONEYTYPE_02)<gold)return errItemNotEnoughMoneytype02;
    if(GetItemCount(price->stone)<stones)return errItemRuneNotEnoughMaterial;
    const int authorization=WsRuneTransferQuote::Authorize(m_pOwner,sc,ss,tc,ts,*price);
    if(authorization!=errSuccess)return authorization;
    int result=SubMoney(MONEYTYPE_02,gold,MONEYLOG_RUNE,0);if(result!=errSuccess)return result;
    result=DeleteItemId(price->stone,static_cast<INT16>(stones),ITEMLOG_RUNE,FALSE,0);
    if(result!=errSuccess){AddMoney(MONEYTYPE_02,gold,MONEYLOG_RUNE,0);return result;}
    target->m_iteminfo.m_wRune[0]=source->m_iteminfo.m_wRune[0];target->m_iteminfo.m_wRune[1]=source->m_iteminfo.m_wRune[1];
    source->m_iteminfo.m_wRune[0]=source->m_iteminfo.m_wRune[1]=0;
    if(source->m_iteminfo.m_byBindType==BINDTYPE_BINDED)target->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,source);CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,target);
    return errSuccess;
}
