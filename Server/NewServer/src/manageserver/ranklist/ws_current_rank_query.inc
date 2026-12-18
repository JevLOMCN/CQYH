// Included only inside CMessageHandler::DoQueryRanklist. The new client's
// ERANK_LIST is carried in a separate marker, preserving all legacy callers.
if (nRankListType & cqyh::ranking::CurrentMarker)
{
    if (!pOnlineRole || !pOnlineRole->pRoleData ||
        !cqyh::ranking::Decode(nRankListType, nativeType, wsType) ||
        nPageNum < 0 || nPageNum >= MAX_RANK_LIST_NODE_COUNT / MAX_RANK_NODE_NUM_PER_PAGE)
        return FALSE;
    const UINT8 group = pOnlineRole->pRoleData->byGroup;
    if (!IsValidGroup(group)) return FALSE;
    pMsg = reinterpret_cast<M2C_QUERY_RANKLIST*>(m_pPacketAllocator->Alloc(sizeof(M2C_QUERY_RANKLIST)));
    if (!pMsg) return FALSE;
    memset(pMsg, 0, sizeof(*pMsg));
    pMsg->wMsg = m2c_query_ranklist;
    pMsg->byRankListType = static_cast<UINT8>(128 | wsType);
    pMsg->nTotalPage = cqyh::ranking::CurrentCountMarker;

    // New native513 has a real GuildID after the historical66-byte identity.
    // Keep the old native struct/wire ABI unchanged; send this versioned body
    // in the existing MS envelope and have Gate expose private905 to the bridge.
    auto sendIdentity = [&](MS_ROLE_DATA* role) {
        if (!role) return;
        char body[68]{}; // client message bytes2..69
        memcpy(body, &role->dwRoleID, 4);
        strxcpy(body + 4, role->szRoleName, ROLE_NAME_LEN);
        body[36] = role->byClass; body[37] = role->bySex; body[38] = role->byVIPLevel;
        auto* guild = CMsGuildMgr::GetInstance().FindGuildByID(role->dwGuildID);
        const UINT32 guildID = guild && guild->GetSvrGroup() == group ? guild->GetID() : 0;
        if (guildID) strxcpy(body + 39, guild->GetName(), GUILD_NAME_LEN);
        memcpy(body + 64, &guildID, 4);
        DoWsCommerceSend(pOnlineRole->dwCliSessionID,
            static_cast<UINT16>(cqyh::ranking::CurrentIdentity), body, sizeof(body));
    };

    if (nativeType < 0)
    {
        // No fabricated activity points or unrelated-score fallback. Still
        // complete the requested list, so the client's previous rows clear.
        DoClientChatMessageToTarget(pOnlineRole->dwCliSessionID, "", 0,
            pOnlineRole->pRoleData->dwRoleID, cltTvShow,
            reinterpret_cast<const char*>(u8"该榜单对应活动暂未开放，暂无排行数据。"), group);
        return _SendClient(pOnlineRole->dwCliSessionID,
            reinterpret_cast<PACKET_BUFFER*>(pMsg), sizeof(*pMsg));
    }

    const bool guildList = nativeType >= rlGuildBegin && nativeType < rlGuildEnd;
    auto* list = CRankListMgr::GetInstance().GetRankList(group, nativeType);
    if (!list) { m_pPacketAllocator->Free(reinterpret_cast<PACKET_BUFFER*>(pMsg)); return FALSE; }
    std::vector<RANK_NODE*> visible;
    const int requiredClass = cqyh::ranking::CurrentClass(wsType);
    for (auto* node = static_cast<RANK_NODE*>(list->Head().pNext);
        node != &list->Rear(); node = static_cast<RANK_NODE*>(node->pNext))
    {
        if (node->llKey <= 0 || static_cast<UINT64>(node->llKey) > 0xffffffffULL) continue;
        const UINT32 id = static_cast<UINT32>(node->llKey);
        if (guildList) {
            auto* guild = CMsGuildMgr::GetInstance().FindGuildByID(id);
            if (!guild || guild->GetSvrGroup() != group) continue;
        } else {
            auto* role = CRoleDataMgr::GetInstance().FindRole(id);
            if (!role || role->byGroup != group || role->byClass > 6 ||
                (requiredClass >= 0 && role->byClass != requiredClass)) continue;
        }
        visible.push_back(node);
    }
    std::vector<RANK_NODE*> history;
    for (auto* node : visible) if (node->nLastRank > 0) history.push_back(node);
    std::sort(history.begin(), history.end(), [](RANK_NODE* a, RANK_NODE* b) {
        return a->nLastRank != b->nLastRank ? a->nLastRank < b->nLastRank : a->llKey < b->llKey;
    });
    std::map<INT64, UINT16> lastRanks;
    for (size_t i = 0; i < history.size(); ++i) lastRanks[history[i]->llKey] = static_cast<UINT16>(i + 1);
    const INT64 own = guildList ? pOnlineRole->pRoleData->dwGuildID : pOnlineRole->pRoleData->dwRoleID;
    for (size_t i = 0; i < visible.size(); ++i) if (visible[i]->llKey == own) {
        pMsg->wSelfRank = static_cast<UINT16>(i + 1); pMsg->wLastSelfRank = lastRanks[own]; break;
    }
    const size_t begin = static_cast<size_t>(nPageNum) * MAX_RANK_NODE_NUM_PER_PAGE;
    for (size_t i = begin; i < visible.size() && i - begin < MAX_RANK_NODE_NUM_PER_PAGE; ++i)
    {
        auto* node = visible[i]; const size_t slot = i - begin;
        const UINT32 id = static_cast<UINT32>(node->llKey);
        if (guildList) {
            auto* guild = CMsGuildMgr::GetInstance().FindGuildByID(id);
            DoClientGuildQueryName(pOnlineRole->dwCliSessionID, guild, 0);
            sendIdentity(CRoleDataMgr::GetInstance().FindRole(guild->GetLeaderID()));
        } else sendIdentity(CRoleDataMgr::GetInstance().FindRole(id));
        pMsg->llKey[slot] = node->llKey;
        pMsg->llValue[slot] = node->llValue;
        pMsg->wLastRank[slot] = lastRanks[node->llKey];
    }
    pMsg->nTotalPage |= static_cast<INT32>(visible.size()); // Exact record count, not page count.
    return _SendClient(pOnlineRole->dwCliSessionID,
        reinterpret_cast<PACKET_BUFFER*>(pMsg), sizeof(*pMsg));
}
