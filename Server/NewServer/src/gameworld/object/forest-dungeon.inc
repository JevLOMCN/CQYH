namespace {
constexpr int ForestMap = 107;
constexpr int ForestBoss = 2768;
constexpr int ForestSource = 106;
constexpr INT64 JoinWait = 25 * GAME_FPS;
constexpr int LootTime = 120 * GAME_FPS;

struct MemberTicket { UINT32 id; UINT32 session; };
struct ForestRequest {
    UINT32 team;
    INT32 source;
    INT64 expires;
    std::vector<MemberTicket> members;
};
struct ForestMember {
    MemberTicket ticket;
    UINT32 team;
    UINT64 instance;
    INT64 expires;
};

std::map<UINT32, ForestRequest> forestRequests;
std::map<UINT32, ForestMember> forestMembers;
struct ForestRun {
    INT64 started{};
    bool settled{};
    std::map<UINT32,MemberTicket> admitted;
};
std::map<UINT64, ForestRun> forestAdmitted;

UINT64 ForestInstance(CScene* scene) { return MakeSceneObjID(ForestMap, scene->GetSceneID()); }

bool ReadyForForest(CRole* role)
{
    return role && role->GetState() == rsPlaying && !role->IsDead() && !role->IsCasting() &&
        role->GetMoveState() != CMS_STALL && !role->GetTrade()->IsTrading() &&
        role->GetCoolDown().CheckReady(MakeCoolDownID(COOLDOWN_MISC, COOLDOWN_MISC_ARREST));
}

bool SameTicket(CRole* role, const MemberTicket& member)
{
    return role && role->GetObjID() == member.id && role->GetSessionID() == member.session;
}

bool JumpToForest(CRole* role)
{
    // Reference map 107 entrance region at tile 974/307. Both PHXs resolve 
    // the same walkable private-copy floor.
    return CGameWorld::GetInstance().JumpTo(role, ForestMap, 0,
        124672 * POINT_PER_CM, 39296 * POINT_PER_CM, 18256 * POINT_PER_CM,
        role->GetFaceDirection());
}

void PruneForestTickets(INT64 now)
{
    std::erase_if(forestRequests, [now](const auto& e) { return e.second.expires <= now; });
    std::erase_if(forestMembers, [now](const auto& e) { return e.second.expires <= now; });
}

void BeginForestDungeon(CRole* role, CNpc* npc)
{
    auto& world = CGameWorld::GetInstance();
    const INT64 now = world.GetGameFrame();
    PruneForestTickets(now);
    if (!role->GetItemBag()->GetItemCount(ForestKey)) {
        Say(role, npc, u8"你没有携带幻境密钥。");
        return;
    }
    auto* team = world.FindTeam(role->GetTeamID());
    if (!team || team->GetLeaderID() != role->GetObjID() || team->GetMemberCount() < 2) {
        Say(role, npc, u8"妖林幻境凶险异常，请由至少两人的队伍队长开启。");
        return;
    }
    const auto* dungeon = CDataManager<DUNGEON_DATA>::GetInstance().GetData(ForestMap);
    if (!dungeon || team->GetMemberCount() > dungeon->nRoleLimit) {
        Say(role, npc, u8"妖林幻境暂不可用，或当前队伍人数超过上限。");
        return;
    }
    if (forestRequests.contains(role->GetObjID())) {
        Say(role, npc, u8"正在开启妖林幻境，请稍候。");
        return;
    }
    ForestRequest request{team->GetTeamID(), role->GetScene()->GetSceneID(), now + JoinWait, {}};
    for (int i = 0; i < team->GetMaxMemberCount(); ++i) {
        const UINT32 id = team->GetMemberTable(i).dwRoleID;
        if (id == INVALID_OBJECT_ID)
            continue;
        auto* member = world.FindValidRole(id);
        if (!ReadyForForest(member) || member->GetScene() != role->GetScene() ||
            member->CanInteract(npc) != errSuccess) {
            Say(role, npc, u8"全队成员需要在管理员附近，且可以立即进入。");
            return;
        }
        if (member->GetLevel() < dungeon->nMinLevel || member->GetLevel() > dungeon->nMaxLevel) {
            Say(role, npc, u8"队伍中有人等级不符合要求，妖林幻境要求40级。");
            return;
        }
        if (member->GetDungeonEnterCount(ForestMap) >= dungeon->nMaxEnterCount) {
            Say(role, npc, u8"队伍中有人今日已挑战过妖林幻境，无法再次开启。");
            return;
        }
        request.members.push_back({id, member->GetSessionID()});
    }
    if (request.members.size() != static_cast<std::size_t>(team->GetMemberCount())) {
        Say(role, npc, u8"队伍人数已变化，请重新确认。");
        return;
    }
    forestRequests.emplace(role->GetObjID(), std::move(request));
    if (!JumpToForest(role)) {
        forestRequests.erase(role->GetObjID());
        Say(role, npc, u8"暂时无法进入妖林幻境。");
    }
}
}

void ForestRoleEntered(CRole* role, CScene* scene)
{
    if (scene->GetSceneTempID() != ForestMap)
        return;
    auto& world = CGameWorld::GetInstance();
    const INT64 now = world.GetGameFrame();
    PruneForestTickets(now);
    const UINT32 roleId = role->GetObjID();
    const UINT64 instance = ForestInstance(scene);
    if (auto ticket = forestMembers.extract(roleId); !ticket.empty()) {
        const auto& member = ticket.mapped();
        if (instance == member.instance && role->GetTeamID() == member.team &&
            SameTicket(role, member.ticket) && role->GetDungeonEnterCount(ForestMap) == 0) {
            role->UpdateDungeonEnterCount(ForestMap);
            forestAdmitted[instance].admitted.insert_or_assign(roleId,MemberTicket{roleId,role->GetSessionID()});
        }
        return;
    }
    auto ticket = forestRequests.extract(roleId);
    if (ticket.empty())
        return;
    const auto& request = ticket.mapped();
    auto* team = world.FindTeam(request.team);
    if (!team || team->GetLeaderID() != roleId || role->GetTeamID() != request.team ||
        request.members.size() != static_cast<std::size_t>(team->GetMemberCount()) ||
        role->GetDungeonEnterCount(ForestMap) != 0 ||
        !role->GetItemBag()->GetItemCount(ForestKey))
        return;
    for (const auto& memberTicket : request.members) {
        auto* member = world.FindValidRole(memberTicket.id);
        if (!SameTicket(member, memberTicket) || member->GetTeamID() != request.team)
            return;
        if (member != role && (!ReadyForForest(member) || !member->GetScene() ||
            member->GetScene()->GetSceneTempID() != ForestSource ||
            member->GetScene()->GetSceneID() != request.source ||
            member->GetDungeonEnterCount(ForestMap) != 0))
            return;
    }

    // Consume the shared key only after the leader arrives in the team's
    // actual MS-created instance. Count each admitted member on their arrival.
    if (role->GetItemBag()->DeleteItemId(ForestKey, 1, ITEMLOG_EXCHANGE, FALSE, ForestMap) != errSuccess)
        return;
    role->UpdateDungeonEnterCount(ForestMap);
    forestAdmitted[instance].started=now;
    forestAdmitted[instance].admitted.insert_or_assign(roleId,MemberTicket{roleId,role->GetSessionID()});
    for (const auto& memberTicket : request.members) {
        if (memberTicket.id == roleId)
            continue;
        auto* member = world.FindValidRole(memberTicket.id);
        forestMembers.insert_or_assign(memberTicket.id, ForestMember{memberTicket, request.team, instance, now + JoinWait});
        if (!JumpToForest(member))
            forestMembers.erase(memberTicket.id);
    }
}

void ForestSceneTick(CScene* scene)
{
    if (scene->GetSceneTempID() != ForestMap ||
        (scene->GetSceneID() + CGameWorld::GetInstance().GetGameFrame()) % GAME_FPS)
        return;
    const auto admitted = forestAdmitted.find(ForestInstance(scene));
    auto check = [&](CRole* role) -> BOOL {
        if (role->GetState() == rsPlaying &&
            (admitted == forestAdmitted.end() || !admitted->second.admitted.contains(role->GetObjID()) ||
             !SameTicket(role,admitted->second.admitted.at(role->GetObjID())))) {
            role->JumpToReturnPos();
        }
        return TRUE;
    };
    scene->TraverseRole(check);
}

void ForestSceneRemoved(CScene* scene)
{
    if (scene->GetSceneTempID() == ForestMap)
        forestAdmitted.erase(ForestInstance(scene));
}

void ForestBossDied(CNpc* npc, CRole* killer)
{
    if (!killer || npc->IsSummoned() || npc->GetHostID() || npc->IsPet() || !npc->GetNpcData() || npc->GetNpcData()->nTemplateID != ForestBoss || !npc->GetSpawnPoint())
        return;
    auto* scene = npc->GetScene();
    if (!scene || scene->GetSceneTempID() != ForestMap || scene->GetState() != edstRuning)
        return;
    const auto admitted = forestAdmitted.find(ForestInstance(scene));
    if (admitted==forestAdmitted.end() || admitted->second.settled || killer->GetScene()!=scene)
        return;
    auto& run=admitted->second;
    const auto participant=run.admitted.find(killer->GetObjID());
    if (participant==run.admitted.end() || !SameTicket(killer,participant->second))
        return;
    run.settled=true;
    const auto seconds=(std::max)(INT64(0),(CGameWorld::GetInstance().GetGameFrame()-run.started)/GAME_FPS);
    std::string summary=Text(u8"妖林幻境挑战胜利！用时 ")+std::to_string(seconds)+Text(u8" 秒。首领掉落已正常生成，请在120秒内拾取，随后返回入口。通关记录已登记。");
    auto settle=[&](CRole* role)->BOOL {
        const auto it=run.admitted.find(role->GetObjID());
        if (it==run.admitted.end() || !SameTicket(role,it->second)) return TRUE;
        role->UpdateDungeonRecordMask(ForestMap);
        CCliMessageHandler::GetInstance().DoOpenDialog(role,0,summary.c_str());
        CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);
        return TRUE;
    };
    scene->TraverseRole(settle);
    scene->Close(LootTime);
}

