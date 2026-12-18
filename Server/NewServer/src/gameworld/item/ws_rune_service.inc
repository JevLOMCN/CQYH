namespace {
struct WsPendingRune {
    UINT64 guid=0;INT32 scene=0,command=0;UINT16 old[2]{},pair[2]{};
    UINT32 progress=0;unsigned active=0;
};
std::map<UINT32,WsPendingRune>& WsRunePreviews(){static auto* previews=new std::map<UINT32,WsPendingRune>;return *previews;}
}
void CItemBag::WsClearRunePending(){if(m_pOwner)WsRunePreviews().erase(m_pOwner->GetObjID());}
INT32 CItemBag::WsSwitchRunePreset(UINT8 container,UINT8 slot,INT32 target)
{
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if((container!=CONSLOT_DEFAULT&&(container!=CONSLOT_EQUIPPED||slot!=NES_MAIN_HAND))||!_CheckValidItemPos(container,slot))return errItemInvalidPos;
    Item* weapon=GetItem(container,slot);if(!weapon)return errItemUnsatisfied;
    if(weapon->m_pTemplate->m_byType!=ITEMTYPE_EQUIP||weapon->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_WEAPON)return errItemUnsatisfied;
    const auto* equip=static_cast<const EQUIP_DATA*>(weapon->m_pTemplate);
    auto& info=weapon->m_iteminfo;
    if(!WsRuneWeaponSupport::Allows(info.m_nTemplateID,m_pOwner->GetClass(),equip->m_byRequireClass,equip->m_dwSecondRuneCostMax)||!cqyh::rune_presets::Tagged(info.m_wRune[4])||target<0||target>1)return errItemUnsatisfied;
    if(cqyh::rune_presets::Active(info.m_wRune[4])!=static_cast<unsigned>(target)){
        if(container==CONSLOT_EQUIPPED&&info.m_nCurDur>0)weapon->OnUnEquip(m_pOwner,EquipmentRefineLevel(slot),m_pOwner->GetClass(),slot);
        std::swap(info.m_wRune[0],info.m_wRune[2]);std::swap(info.m_wRune[1],info.m_wRune[3]);
        const auto progress=info.m_dwCostMoney;
        info.m_dwCostMoney=cqyh::rune_presets::InactiveProgress(info.m_wRune[5]);
        info.m_wRune[5]=static_cast<UINT16>(cqyh::rune_presets::PackProgress(progress));
        info.m_wRune[4]=static_cast<UINT16>(cqyh::rune_presets::Marker(target));
        if(container==CONSLOT_EQUIPPED&&info.m_nCurDur>0)weapon->OnEquip(m_pOwner,EquipmentRefineLevel(slot),m_pOwner->GetClass(),slot);
    }
    WsClearRunePending();CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,weapon);
    if(container==CONSLOT_EQUIPPED)CCliMessageHandler::GetInstance().DoSyncSpellBook(m_pOwner);
    return errSuccess;
}
INT32 CItemBag::WsRuneService(INT32 command,UINT8 container,UINT8 slot,INT32 parameter,UINT16 out[3])
{
    out[0]=out[1]=out[2]=0;
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if((container!=CONSLOT_DEFAULT&&(container!=CONSLOT_EQUIPPED||slot!=NES_MAIN_HAND))||!_CheckValidItemPos(container,slot))return errItemInvalidPos;
    Item* weapon=GetItem(container,slot);if(!weapon)return errItemNotFound;
    if(weapon->m_pTemplate->m_byType!=ITEMTYPE_EQUIP||weapon->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_WEAPON)return errItemRuneError;
    const auto* equip=static_cast<const EQUIP_DATA*>(weapon->m_pTemplate);
    const int runeClass=WsRuneWeaponSupport::ClassOf(weapon->m_iteminfo.m_nTemplateID);
    if(runeClass<0||!equip->m_dwSecondRuneCostMax)return errItemCannotUse;
    if(!WsRuneWeaponSupport::Allows(weapon->m_iteminfo.m_nTemplateID,m_pOwner->GetClass(),equip->m_byRequireClass,equip->m_dwSecondRuneCostMax))return errItemUnsatisfied;
    INT32 group=1;
    if(m_pOwner->GetVIPLevel()<vlLevel2){
        CNpc* npc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());if(!npc)return errNpcNotFound;
        const int result=m_pOwner->CanInteract(npc);if(result!=errSuccess)return result;
        if(!npc->GetNpcData()->bInteractRune)return errNpcNoSuchFunction;
        group=npc->GetNpcData()->nRuneGroup;
    }
    CNpc* completePoolNpc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    if(completePoolNpc&&completePoolNpc->GetNpcData()&&completePoolNpc->GetNpcData()->bInteractRune&&
       WsRuneScope::IsCompleteNpc(completePoolNpc->GetNpcData()->nTemplateID)&&
       m_pOwner->CanInteract(completePoolNpc)==errSuccess)
        group=WsRuneScope::CompletePoolGroup;
    if(!m_pOwner->GetScene())return errItemCannotUse;
    auto& info=weapon->m_iteminfo;auto& previews=WsRunePreviews();
    const bool tagged=cqyh::rune_presets::Tagged(info.m_wRune[4]);
    const unsigned active=cqyh::rune_presets::Active(info.m_wRune[4]);
    auto refresh=[&]{
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,weapon);
        if(container==CONSLOT_EQUIPPED)CCliMessageHandler::GetInstance().DoSyncSpellBook(m_pOwner);
    };
    auto unwear=[&]{if(container==CONSLOT_EQUIPPED&&info.m_nCurDur>0)weapon->OnUnEquip(m_pOwner,EquipmentRefineLevel(slot),m_pOwner->GetClass(),slot);};
    auto wear=[&]{if(container==CONSLOT_EQUIPPED&&info.m_nCurDur>0)weapon->OnEquip(m_pOwner,EquipmentRefineLevel(slot),m_pOwner->GetClass(),slot);};
    if(command==74){
        if(parameter!=1||tagged)return errItemCannotUse;
        // Never reinterpret an older item's nonempty additional rune words.
        if(info.m_wRune[2]||info.m_wRune[3]||info.m_wRune[4]||info.m_wRune[5])return errItemCannotUse;
        if(GetMoney(MONEYTYPE_02)<2000000)return errItemNotEnoughMoneytype02;
        int result=SubMoney(MONEYTYPE_02,2000000,MONEYLOG_RUNE,0);if(result!=errSuccess)return result;
        info.m_wRune[4]=static_cast<UINT16>(cqyh::rune_presets::Marker(0));
        WsClearRunePending();refresh();out[0]=0;out[1]=info.m_wRune[0];out[2]=info.m_wRune[1];return errSuccess;
    }
    if(command==75){
        if(!tagged||parameter<0||parameter>1)return errItemCannotUse;
        const int result=WsSwitchRunePreset(container,slot,parameter);if(result!=errSuccess)return result;
        out[0]=static_cast<UINT16>(parameter);out[1]=info.m_wRune[0];out[2]=info.m_wRune[1];return errSuccess;
    }
    if(command==73||command==77){
        auto it=previews.find(m_pOwner->GetObjID());if(it==previews.end())return errItemCannotUse;
        const auto pending=it->second;
        if(pending.guid!=info.m_llGuid||pending.command!=(command==73?72:76))return errItemCannotUse;
        if(pending.scene!=m_pOwner->GetScene()->GetSceneID()||pending.active!=active||pending.progress!=info.m_dwCostMoney||pending.old[0]!=info.m_wRune[0]||pending.old[1]!=info.m_wRune[1]){WsClearRunePending();return errItemCannotUse;}
        unwear();info.m_wRune[0]=pending.pair[0];info.m_wRune[1]=pending.pair[1];wear();WsClearRunePending();refresh();out[0]=1;return errSuccess;
    }
    if(command!=72&&command!=76)return errItemCannotUse;
    if(!info.m_wRune[0]||!info.m_wRune[1])return errItemNotDoubleRune;
    if(WsRuneMaterialPolicy::StoneClass(parameter)!=runeClass)return errItemTypeMismatch;
    const int stones=command==72?1:10,gold=command==72?100000:1000000;
    if(GetMoney(MONEYTYPE_02)<gold)return errItemNotEnoughMoneytype02;
    if(GetItemCount(parameter)<stones)return errItemRuneNotEnoughMaterial;
    const auto* a=CDataManager<RUNE_DATA>::GetInstance().GetData(info.m_wRune[0]);
    const auto* b=CDataManager<RUNE_DATA>::GetInstance().GetData(info.m_wRune[1]);
    if(!a||!b)return errItemCannotUse;
    const int best=a->nRarity>=b->nRarity?0:1,keep=command==72?best:1-best,replace=1-keep;
    Item snapshot;snapshot.m_pTemplate=weapon->m_pTemplate;snapshot.m_iteminfo=info;
    snapshot.m_iteminfo.m_wRune[0]=info.m_wRune[keep];snapshot.m_iteminfo.m_wRune[1]=info.m_wRune[replace];
    int candidate=0;
    if(command==72&&m_pOwner->GetRuneRootCount(rrrAdvanced,runeClass)+1>=RUNE_ROOT_ADVANCED){
        auto& manager=CDataManager<RUNE_DATA>::GetInstance();const RUNE_DATA* selected=nullptr;
        // 'keep' refers to the original pair; do not compare the replaced spell.
        const int excluded=keep==0?a->nSpellID:b->nSpellID;
        for(const auto* row=manager.GetFirstData();row;row=manager.GetNextData())if(row->nClass==runeClass&&row->nGroup<=group&&row->nSpellID!=excluded)
            if(!WsRuneScope::IsCompleteGroup(group)||WsRuneScope::IsLegal(row->nRuneID,row->nClass,row->nSpellID,row->nRuneSlot))
            if(!selected||row->nRarity>selected->nRarity||(row->nRarity==selected->nRarity&&row->nPriority>selected->nPriority))selected=row;
        if(selected)candidate=selected->nRuneID;
    }else candidate=CItemMgr::GetInstance().GenerateRandomRuneDataAdvanced(m_pOwner->GetServerGroup(),&snapshot,runeClass,m_pOwner->GetLevel(),group);
    if(candidate<=0)return errItemCannotUse;
    WsPendingRune pending;pending.guid=info.m_llGuid;pending.scene=m_pOwner->GetScene()->GetSceneID();pending.command=command;pending.active=active;pending.progress=info.m_dwCostMoney;
    for(int i=0;i<2;++i)pending.old[i]=pending.pair[i]=info.m_wRune[i];pending.pair[replace]=static_cast<UINT16>(candidate);
    // Allocate/map the candidate before charging, restoring any prior preview
    // if a payment failure occurs. The equipped weapon is never a scratch pad.
    const auto previous=previews.find(m_pOwner->GetObjID());const bool had=previous!=previews.end();const WsPendingRune old=had?previous->second:WsPendingRune{};
    previews[m_pOwner->GetObjID()]=pending;
    int result=SubMoney(MONEYTYPE_02,gold,MONEYLOG_RUNE,0);
    if(result==errSuccess){result=DeleteItemId(parameter,static_cast<INT16>(stones),ITEMLOG_RUNE,FALSE,0);if(result!=errSuccess)AddMoney(MONEYTYPE_02,gold,MONEYLOG_RUNE,0);}
    if(result!=errSuccess){if(had)previews[m_pOwner->GetObjID()]=old;else WsClearRunePending();return result;}
    if(command==72){m_pOwner->IncRuneRootCount(rrrAdvanced,runeClass);CCliMessageHandler::GetInstance().DoWsRuneNodes(m_pOwner);}
    out[0]=1;out[1]=pending.pair[0];out[2]=pending.pair[1];return errSuccess;
}
