// Included once by ws_privilege_runtime.cpp. Game thread only.
namespace cqyh::supply {
constexpr Product ClassGear(int cls){
    switch(cls){
    case clsWarrior:return {1,99999100,500000};
    case clsMage:return {2,99999102,500000};
    case clsTaoist:return {3,99999104,500000};
    case clsRogue:return {4,99999106,500000};
    case clsArcher:return {5,99999108,500000};
    case clsSpear:return {6,99999110,500000};
    case clsSorcerer:return {7,99999119,500000};
    default:return {};
    }
}
static bool Eligible(CRole* role){
    const auto& card=role->GetWsPrivilege().State();
    return card.Current()==cqyh::privilege::kSupremeType &&
        card.Active(CGameWorld::GetInstance().GetGameTime()) &&
        role->GetState()==rsPlaying && !role->IsLoading() && !role->IsDead() &&
        !role->IsFreeMode() && !role->GetTrade()->IsTrading() &&
        role->GetStall()->GetStallState()==essNotOpen;
}
static bool BuyOne(CRole* role,Product product){
    // Only inventory replenishment, never convert silver, spend tokens or
    // accept a changed shop slot. BuyItem rechecks card, map, weight and space.
    // Shop 107 has table Index 1..N. FindShopData and BuyItem both take
    // zero-based vector slots. Reject a changed layout before spending gold.
    if(product.index<=0)return false;
    const int slot=product.index-1;
    const auto* row=CNpcShopMgr::GetInstance().FindShopData(107,slot);
    if(!row || row->m_nIndex!=product.index || !row->m_pItemTemplate || row->m_nItemID!=product.id ||
       row->m_pItemTemplate->m_nTemplateID!=product.id || row->m_nItemCount!=1 ||
       row->m_nCostItemID1!=MONEYTYPE_02 || row->m_nCostValue1!=product.price ||
       row->m_nCostItemID2!=MONEYTYPE_INVALID ||
       role->GetLevel()<row->m_pItemTemplate->m_byRequireLevel ||
       role->GetItemBag()->GetMoney(MONEYTYPE_02,TRUE)<product.price)return false;
    if(product.id!=SunPack.id && (row->m_pItemTemplate->m_byType!=ITEMTYPE_EQUIP ||
       row->m_pItemTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_OFFHAND ||
       !(row->m_pItemTemplate->m_byRequireClass&(1u<<role->GetClass()))))return false;
    const int code=role->BuyItem(107,slot,1);
    if(std::getenv("CQYH_WS_PICKUP_TRACE"))
        INF("WS auto supply role=%u template=%d price=%d result=%d",role->GetObjID(),product.id,product.price,code);
    return code==errSuccess;
}
static void Refill(CRole* role,const Options& o){
    if((!o.buyGear&&!o.buyPotion)||!Eligible(role))return;
    auto* bag=role->GetItemBag();
    const auto gear=ClassGear(role->GetClass());
    bool needGear=o.buyGear && gear.id && !bag->GetItem(CONSLOT_RECOVER,0);
    bool needSun=o.buyPotion;
    if(!needGear&&!needSun)return;
    // One scan of both bags. Record positions by value before invoking MoveItem.
    int best=0,con=0,slot=0;
    for(int c:{CONSLOT_DEFAULT,CONSLOT_RESOURCE}){
        bag->Begin(c);
        while(const auto* item=bag->Next(c)){
            const auto& info=item->m_iteminfo;
            const int id=info.m_nTemplateID;
            if(IsSunSupply(id)&&info.m_nCurDur>0)needSun=false;
            if(!needGear||info.m_nCurDur<=0)continue;
            const int rank=id==gear.id?2:(id==421||id==99999118?1:0);
            if(rank>best && item->m_pTemplate && item->m_pTemplate->m_byRequireLevel<=role->GetLevel()){best=rank;con=c;slot=info.m_byItemSlot;}
        }
    }
    if(needSun)BuyOne(role,SunPack);
    if(!needGear||bag->GetItem(CONSLOT_RECOVER,0))return;
    if(!best){
        if(bag->GetItemCount(gear.id)>0 || !BuyOne(role,gear))return;
        for(int c:{CONSLOT_DEFAULT,CONSLOT_RESOURCE}){
            bag->Begin(c);
            while(const auto* item=bag->Next(c)){
                if(item->m_iteminfo.m_nTemplateID==gear.id){con=c;slot=item->m_iteminfo.m_byItemSlot;best=2;break;}
            }
            if(best)break;
        }
    }
    if(best){
        const auto* item=bag->GetItem(con,slot);
        if(!item || bag->GetItem(CONSLOT_RECOVER,0))return;
        const int id=item->m_iteminfo.m_nTemplateID;
        if(id!=gear.id && id!=421 && id!=99999118)return;
        const int code=bag->MoveItem(con,slot,CONSLOT_RECOVER,0);
        if(std::getenv("CQYH_WS_PICKUP_TRACE"))
            INF("WS auto equip role=%u template=%d result=%d",role->GetObjID(),id,code);
    }
}
void OnLoot(CRole* role,unsigned long long guid,int id){
    if(!guid || Classify(id)==Tier::Keep)return;
    const auto it=battles.find(role->GetObjID());
    if(it==battles.end() || it->second.owner!=role || !it->second.active ||
       it->second.scene!=role->GetScene() || !Eligible(role))return;
    const auto options=ReadOptions(role);
    if(!options.salvage)return;
    auto* bag=role->GetItemBag();
    if(bag->GetFreeSlots(CONSLOT_DEFAULT)<MAX_DECOMPOSE_ITEM_COUNT-1)return;
    bag->Begin(CONSLOT_DEFAULT);
    while(const auto* item=bag->Next(CONSLOT_DEFAULT)){
        const auto& info=item->m_iteminfo;
        if(info.m_llGuid!=guid)continue;
        if(info.m_nTemplateID!=id || !item->m_pTemplate || item->m_pTemplate->m_byType!=ITEMTYPE_EQUIP ||
           item->m_pTemplate->m_nCanDecompose!=1 || info.m_byIdentified!=IDENTIFY_TYPE_YES ||
           !MaySalvage(options,info))return;
        const int slot=info.m_byItemSlot; // Decompose destroys the item on success.
        const int code=bag->Decompose(CONSLOT_DEFAULT,slot);
        if(code==errSuccess)
            it->second.salvaged.record(static_cast<unsigned>(CGameWorld::GetInstance().GetGameFrame()),
                                       role->GetSessionID(),slot);
        if(std::getenv("CQYH_WS_PICKUP_TRACE"))
            INF("WS auto salvage role=%u template=%d result=%d slot=%d",role->GetObjID(),id,code,slot);
        return;
    }
}
bool IsRepeatSalvage(CRole* role,int container,int slot){
    if(container!=CONSLOT_DEFAULT)return false;
    const auto it=battles.find(role->GetObjID());
    if(it==battles.end() || it->second.owner!=role || it->second.scene!=role->GetScene())return false;
    const unsigned now=static_cast<unsigned>(CGameWorld::GetInstance().GetGameFrame());
    if(!it->second.salvaged.recent(now,role->GetSessionID(),slot,CONVERT_TIME(1000)))return false;
    if(std::getenv("CQYH_WS_PICKUP_TRACE"))
        INF("WS auto salvage duplicate role=%u slot=%d frame=%u",role->GetObjID(),slot,now);
    return true;
}
}
