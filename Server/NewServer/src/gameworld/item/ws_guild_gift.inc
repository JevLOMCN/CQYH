// Player-funded equal guild gifts. The world thread validates the complete
// batch before changing any wallet; no mail or offline-role mutation.
INT32 CItemBag::WsGuildGift(const std::vector<UINT32>& ids, INT32 total) {
    if(!m_pOwner||m_pOwner->GetState()!=rsPlaying||!m_pOwner->GetGuildID())return errGuildNoGuild;
    if(ids.empty()||ids.size()>GUILD_MAX_MEMBER_COUNT||total<=0||total>ONE_TIME_MAX_MONEY||total%ids.size()!=0)return errGuildFailed;
    const INT32 each=static_cast<INT32>(total/ids.size());
    if(each<=0||INT64(each)*ids.size()!=total)return errGuildFailed;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(GetMoney(MONEYTYPE_02,TRUE)<total)return errItemNotEnoughMoneytype02;
    auto* guild=CGuildMgr::GetInstance().FindGuild(m_pOwner->GetGuildID());
    if(!guild||!guild->GetMember(m_pOwner->GetObjID()))return errGuildNoGuild;
    std::vector<CRole*> members;members.reserve(ids.size());
    std::set<UINT32> seen;
    for(const auto id:ids) {
        if(!id||!seen.insert(id).second||!guild->GetMember(id))return errGuildNotMember;
        auto* target=CGameWorld::GetInstance().FindValidRole(id);
        if(!target||target->GetState()!=rsPlaying)return errGuildTargetNotOnline;
        if(target->GetGuildID()!=m_pOwner->GetGuildID()||target->GetServerGroup()!=m_pOwner->GetServerGroup())return errGuildNotMember;
        if(target->GetTrade()->IsTrading())return errItemTrading;
        auto* bag=target->GetItemBag();
        const INT64 after=bag->m_moneys[MONEYTYPE_02]+each-(target==m_pOwner?total:0);
        if(after<0||after>bag->m_moneys_limit[MONEYTYPE_02]||after>MAX_MONEY)return errItemTotalMoneyExceeded;
        members.push_back(target);
    }
    // No callbacks/yields between preflight and these wallet mutations. A
    // player transfer is not monster income: never apply FCM/loot multipliers.
    const int result=SubMoney(MONEYTYPE_02,total,MONEYLOG_PLAYER_TRADE,0);
    if(result!=errSuccess)return result;
    for(auto* target:members) {
        auto* bag=target->GetItemBag();bag->m_moneys[MONEYTYPE_02]+=each;
        if(bag->m_moneys_daily_earned_limit[MONEYTYPE_02]>0)bag->m_moneys_daily_earned[MONEYTYPE_02]=static_cast<INT32>((std::min)(INT64(2147483647),INT64(bag->m_moneys_daily_earned[MONEYTYPE_02])+each));
        if(bag->m_moneys_weekly_earned_limit[MONEYTYPE_02]>0)bag->m_moneys_weekly_earned[MONEYTYPE_02]=static_cast<INT32>((std::min)(INT64(2147483647),INT64(bag->m_moneys_weekly_earned[MONEYTYPE_02])+each));
        CCliMessageHandler::GetInstance().DoSendMoneyChange(target,MONEYTYPE_02,bag->m_moneys[MONEYTYPE_02],bag->m_moneys_daily_earned[MONEYTYPE_02],bag->m_moneys_daily_used[MONEYTYPE_02],bag->m_moneys_weekly_earned[MONEYTYPE_02],bag->m_moneys_weekly_used[MONEYTYPE_02]);
        CCliMessageHandler::GetInstance().DoDLAddMoney(target->GetSessionID(),m_pOwner->GetObjID(),target->GetObjID(),MONEYTYPE_02,each,MONEYLOG_PLAYER_TRADE,0);
        CCliMessageHandler::GetInstance().DoSaveRole(target,FALSE);
    }
    CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
    INF("WS guild equal gift sender=%u guild=%u count=%u each=%d total=%d",m_pOwner->GetObjID(),m_pOwner->GetGuildID(),unsigned(ids.size()),each,total);
    return errSuccess;
}
