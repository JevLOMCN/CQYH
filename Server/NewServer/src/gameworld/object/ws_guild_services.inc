// World thread only. Both the guide and the pedestal use one price and one validation path.
#ifndef _ROBOT
namespace ws_guild_service {
constexpr int Ask=944410, Accept=944411, Cancel=944412, Warehouse=944413;
inline const char* U(const char8_t* t){return reinterpret_cast<const char*>(t);}
inline bool Handles(int id){return id==6784||id==6245||id==8611;}
inline int Talk(CRole* role,CNpc* npc,int option,int& pending){
    if(!npc||!npc->GetNpcData()||!Handles(npc->GetNpcData()->nTemplateID))return errNpcNotFound;
    if(role->CanInteract(npc)!=errSuccess)return errNpcNotFound;
    auto& handler=CCliMessageHandler::GetInstance();
    const int id=npc->GetNpcData()->nTemplateID;
    const auto reply=[&](const std::string& body){
        return handler.DoOpenDialog(role,npc->GetObjID(),body.c_str())?errSuccess:errNpcNotFound;
    };
    const bool confirmed=pending==Accept;
    pending=0;
    if(id==6784){
        if(option!=0&&option!=Warehouse)return errNpcNotFound;
        if(!role->GetGuildID())return reply(U(u8"您还没有加入公会。加入公会并达到30级后可使用公会仓库。<#INS:S2>关于公会仓库<#INS/>"));
        if(role->GetLevel()<30)return reply(U(u8"达到30级后可使用公会仓库。<#INS:S2>关于公会仓库<#INS/>"));
        if(!handler.DoMSGuildViewStorage(role->GetObjID(),0))return reply(U(u8"仓库暂时无法连接，请稍后再试。"));
        return reply(U(u8"我以龙家百年声誉向你保证，存入我库中的物品一样都不会丢失，你尽管放心。<#UI:GuildWarehouse>公会仓库<#UI/><#INS:S2>关于公会仓库<#INS/>"));
    }
    const int price=g_GWConfig.Sabac.nErectStatusCost;
    if(price<=0)return reply(U(u8"城主雕像暂未开放。"));
    const auto fee=std::to_string(price)+U(u8"金币");
    if(option==0)return reply(std::string(U(u8"只有当前占领沙巴克的公会会长，才可在比奇城树立城主雕像。攻城战期间暂停办理。树立一次需缴纳"))+fee+U(u8"，无需比较战斗力。<#SO:944410>我要立雕像<#SO/><#SO:944412>暂时不用<#SO/>"));
    if(option==Cancel)return reply(U(u8"已取消，未扣除金币。"));
    if(option!=Ask&&option!=Accept)return errNpcNotFound;
    const auto owner=CSabacMgr::GetInstance().GetOccupyGuildID(role->GetServerGroup());
    auto* guild=owner?CGuildMgr::GetInstance().FindGuild(owner):nullptr;
    if(!guild||owner!=role->GetGuildID()||guild->GetLeaderID()!=role->GetObjID())
        return reply(U(u8"只有当前占领沙巴克的公会会长才可树立城主雕像。"));
    auto* scene=CGameWorld::GetInstance().FindScene(MakeSceneObjID(g_GWConfig.Sabac.nSceneTempID,0));
    if(!scene)return reply(U(u8"暂时无法确认沙巴克战况，请稍后再试。"));
    if(scene->IsSabacStarted())return reply(U(u8"攻城战期间不能树立雕像。"));
    if(option==Ask){
        pending=Accept;
        return reply(std::string(U(u8"请确认是否花费"))+fee+U(u8"树立城主雕像？<#SO:944411>确认树立<#SO/><#SO:944412>取消<#SO/>"));
    }
    if(!confirmed)return reply(U(u8"请重新确认树立雕像。"));
    auto* bag=role->GetItemBag();
    if(bag->SubMoney(MONEYTYPE_02,price,MONEYLOG_ERECT_STATUS,0)!=errSuccess)return reply(U(u8"金币不足，未树立雕像。"));
    if(!handler.DoMSErectStatue(role)){
        const int result=bag->AddMoney(MONEYTYPE_02,price,MONEYLOG_ERECT_STATUS,0);
        LOG_CHECK_ERROR(result==errSuccess);
        return reply(U(u8"雕像请求发送失败，请核对金币余额。"));
    }
    handler.DoSaveRole(role,FALSE);
    return reply(U(u8"已提交城主雕像，请到比奇城雕像底座查看。"));
}
}
#endif
