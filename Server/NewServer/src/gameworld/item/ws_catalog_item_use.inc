{
    // Use the existing all-or-nothing gift delivery path. Require both slots
    // before the optional roll so one empty slot cannot be used to reroll.
    cqyh::catalog_bundles::Bundle guildGift{1505009};
    int guildExperience=0;
    const auto* bundle=cqyh::catalog_bundles::Find(item->m_pTemplate->m_nTemplateID);
    cqyh::catalog_bundles::Bundle materials{1500813};
    if(item->m_pTemplate->m_nTemplateID==1500813){
        for(int i=0;i<4;++i)materials.awards[i]=cqyh::catalog_bundles::Item(120001+i,25,true);
        bundle=&materials;
    }
    if(item->m_pTemplate->m_nTemplateID==1505009){
        const int node=cqyh::rift::guild_week::Node();
        if(node<1||node>5)return errItemCannotUse;
        if(GetFreeSlots(CONSLOT_DEFAULT)<2)return errItemBagFull;
        constexpr int runePercent=10,redMoonExperience=50000;
        guildGift.awards[0]=cqyh::catalog_bundles::Item(140001,node,true);
        if(g_Random(100)<runePercent)guildGift.awards[1]=cqyh::catalog_bundles::RuneForClass(1,true);
        if(node>=3)guildExperience=redMoonExperience;
        bundle=&guildGift;
    }
    if(bundle)
    {
        if (item->m_iteminfo.m_nCurDur<=0 || item->m_pTemplate->m_byDurType!=DURTYPE_STACK)
            return errItemUnsatisfied;

        if (bundle->title)
        {
            const auto id=static_cast<UINT8>(bundle->title);
            const auto* title=GetTitleTemplate(id);
            const auto now=CGameWorld::GetInstance().GetGameTime();
            if (!title || title->m_nValidTime<=0 || now>0x7fffffffu-static_cast<UINT32>(title->m_nValidTime))
                return errItemCannotUse;
            auto& titles=m_pOwner->GetTitle();
            // Preserve a player's active title and unused gift. Native AddTitle
            // emits a new timer without updating an existing title's save data.
            if (titles.IsTitleExist(id)) return errItemUnsatisfied;
            if (!titles.SetTitleExpiry(id,now+static_cast<UINT32>(title->m_nValidTime))) return errItemCannotUse;
            _OnUseItemSuccess(conslot,itemslot,item);
            return errSuccess;
        }

        if (bundle->extraExp)
        {
            const int current = m_pOwner->GetExtraExp();
            if (current < 0 || current > cqyh::extra_exp::Limit - bundle->extraExp)
                return errItemCannotUse;
        }

        constexpr auto silver=MONEYTYPE_01;
        const auto limitReached=[](INT64 amount, INT64 used, INT64 limit) { return limit>0 && amount>limit-used; };
        if (bundle->silver)
        {
            // AddMoney can partially credit ordinary gains at these limits.
            // A gift is delivered only if its entire authored amount fits.
            if (m_pOwner->GetFcmState()!=fcmsFull) return errItemUnsatisfied;
            if (limitReached(bundle->silver,m_moneys_daily_earned[silver],m_moneys_daily_earned_limit[silver]))
                return errItemDailyMoneyExceeded;
            if (limitReached(bundle->silver,m_moneys_weekly_earned[silver],m_moneys_weekly_earned_limit[silver]))
                return errItemWeekMoneyExceeded;
            if (bundle->silver>m_moneys_limit[silver]-m_moneys[silver]) return errItemTotalMoneyExceeded;
        }

        const int classIndex=m_pOwner->GetClass();
        if (classIndex<0 || classIndex>=7) return errItemUnsatisfied;
        struct PlannedItem { const ITEM_DATA* data; int count; bool bound; };
        std::vector<PlannedItem> plan;
        const auto freeSlots=static_cast<std::size_t>(GetFreeSlots(CONSLOT_DEFAULT));
        for (const auto& award:bundle->awards)
        {
            if (award.count==0) break;
            const auto* data=GetItemData(award.templates[classIndex]);
            if (!data) return errItemUnknown;
            const int capacity=data->m_byDurType==DURTYPE_STACK ? data->m_nDur : 1;
            if (capacity<=0) return errItemUnknown;
            for (int count=award.count; count>0; )
            {
                if (plan.size()==freeSlots) return errItemBagFull;
                const int perSlot=(std::min)(capacity,count);
                const bool giftBound=bundle->inheritGiftBinding&&
                    (item->m_iteminfo.m_byBindType==BINDTYPE_BINDED||item->m_iteminfo.m_byBindType==BINDTYPE_BOP||item->m_iteminfo.m_byBindType==BINDTYPE_BOU);
                plan.push_back({data,perSlot,award.bound||giftBound});
                count-=perSlot;
            }
        }

        std::vector<UINT8> slots;
        for (int i=0;i<m_con_sizes[CONSLOT_DEFAULT] && slots.size()<plan.size();++i)
        {
            const auto slot=static_cast<UINT8>(i);
            if (!GetItem(CONSLOT_DEFAULT,slot)) slots.push_back(slot);
        }
        if (slots.size()!=plan.size()) return errItemBagFull;

        auto& itemManager=CItemMgr::GetInstance();
        std::vector<Item*> output;
        output.reserve(plan.size());
        for (const auto& reward:plan)
        {
            Item* minted=itemManager.GenerateItem(reward.data,reward.count);
            if (!minted)
            {
                for (Item* created:output) itemManager.DestroyItem(created);
                return errItemUnknown;
            }
            if (reward.bound) minted->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
            output.push_back(minted);
        }

        std::size_t delivered=0;
        for (;delivered<output.size();++delivered)
        {
            nResult=AddItemToDefaultCon(output[delivered],CONSLOT_DEFAULT,slots[delivered],ITEMLOG_PACKAGE);
            if (nResult!=errSuccess) break;
        }
        if (delivered==output.size())
            nResult=bundle->silver ? AddMoney(silver,bundle->silver,MONEYLOG_PACKAGE,bundle->templateId) : errSuccess;
        if (nResult!=errSuccess)
        {
            for (std::size_t i=0;i<delivered;++i)
                DeleteItemPos(CONSLOT_DEFAULT,slots[i],plan[i].count,ITEMLOG_PACKAGE,bundle->templateId);
            for (std::size_t i=delivered;i<output.size();++i) itemManager.DestroyItem(output[i]);
            return nResult;
        }

        if (bundle->extraExp) m_pOwner->AddExtraExp(bundle->extraExp);
        if(guildExperience)m_pOwner->AddExp(guildExperience,FALSE,FALSE);
        _OnUseItemSuccess(conslot,itemslot,item);
        return errSuccess;
    }

}
