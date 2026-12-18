// Inside CItemBag::UseItem after the normal bag, cooldown, arena and combat checks.
if(item->m_pTemplate->m_nTemplateID==80014){
    auto& game=CGameWorld::GetInstance();
    auto* team=game.FindTeam(m_pOwner->GetTeamID());
    auto reject=[&](const char8_t* msg){
        m_pOwner->Say(m_pOwner->GetObjID(),cltTvShow,reinterpret_cast<const char*>(msg));
        return errItemNoConsumeUse;
    };
    CRole* other=nullptr;
    if(team && m_pOwner->GetScene()){
        for(int slot=0;slot<team->GetMaxMemberCount();++slot){
            const auto id=team->GetMemberTable(slot).dwRoleID;
            if(!id||id==INVALID_OBJECT_ID||id==m_pOwner->GetObjID())continue;
            auto* member=game.FindValidRole(id);
            if(!member||member->GetScene()!=m_pOwner->GetScene()||member->IsDead()||
                member->GetTeamID()!=m_pOwner->GetTeamID()||!cqyh::brother::Same(m_pOwner,member))continue;
            if(other)return reject(u8"当前地图的队伍里有多位结义兄弟，请与要共饮的兄弟单独组队。");
            other=member;
        }
    }
    if(!other)return reject(u8"请与一位结义兄弟组队，同在一张地图时再使用情谊酒。");
    if(item->m_iteminfo.m_nCurDur<=0||!cqyh::brother::CreditWine(m_pOwner,other))
        return reject(u8"暂时无法共饮，未消耗情谊酒。");
    _OnUseItemSuccess(conslot,itemslot,item);
    auto& handler=CCliMessageHandler::GetInstance();
    handler.DoSaveRole(m_pOwner,FALSE);
    handler.DoSaveRole(other,FALSE);
    m_pOwner->Say(m_pOwner->GetObjID(),cltTvShow,reinterpret_cast<const char*>(u8"你对结义兄弟使用了情谊酒，获得100情谊值。"));
    other->Say(other->GetObjID(),cltTvShow,reinterpret_cast<const char*>(u8"结义兄弟对你使用了情谊酒，获得100情谊值。"));
    return errSuccess;
}
