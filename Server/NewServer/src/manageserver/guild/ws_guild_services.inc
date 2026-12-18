// Extra WS guild operations use the existing variable850 transport; ordinary
// native messages and persistent guild/member layouts stay unchanged.
#include "guild/ms_guild.h"
#include "guild/ms_guild_mgr.h"
#include "guild/ms_guild_member.h"
#include <map>
namespace WsGuildServices {
using Key=std::pair<UINT32,UINT32>;
static std::map<Key,UINT32> requests;
static void SendGuild(CMsGuild* guild,unsigned type,unsigned source,bool officers) {
    Bytes body;Put(body,type,4);Put(body,source,4);
    for(auto* m=guild->GetFirstGuildMember();m;m=guild->GetNextGuildMember()) {
        if(officers&&m->GetPosition()>GUILD_POSITION_SUBLEADER)continue;
        auto* player=COnlineRoleDataMgr::GetInstance().FindOnlineRoleByRoleID(m->GetRoleID());
        if(player)Send(player->dwCliSessionID,641,body);
    }
}
static bool Handle(unsigned operation,const unsigned char* p,unsigned count,MS_ONLINE_ROLE_DATA* online) {
    if(operation!=178&&operation!=582&&operation!=583)return false;
    auto& handler=CMessageHandler::GetInstance();
    auto fail=[&](int error){handler.DoErrorNotify(online->dwCliSessionID,error,0,0);return true;};
    auto* role=online->pRoleData;auto& manager=CMsGuildMgr::GetInstance();
    auto* guild=manager.FindGuildByID(role->dwGuildID);
    if(!guild||!guild->GetMember(role->dwRoleID))return fail(errGuildNoGuild);
    if(operation==178) {
        if(count!=1)return fail(errGuildFailed);
        Bytes records(2,0);unsigned n=0;
        for(auto* w=manager.FirstWarData();w;w=manager.NextWarData()) {
            auto* a=manager.FindGuildByID(w->dwIntruderID);auto* d=manager.FindGuildByID(w->dwDefenderID);
            if(!a||!d||a->GetSvrGroup()!=guild->GetSvrGroup()||d->GetSvrGroup()!=guild->GetSvrGroup())continue;
            if(w->dwIntruderID!=guild->GetID()&&w->dwDefenderID!=guild->GetID())continue;
            if(n>=100)break;
            Put(records,w->dwBeginDayTime,4);Put(records,w->dwIntruderID,4);Put(records,w->dwDefenderID,4);Put(records,w->nWarResult,1);++n;
        }
        records[0]=static_cast<unsigned char>(n&255);records[1]=static_cast<unsigned char>(n>>8);Send(online->dwCliSessionID,639,records);return true;
    }
    if(count!=(operation==582?4u:5u))return fail(errGuildFailed);
    auto* member=guild->GetMember(role->dwRoleID);
    if(member->GetPosition()<GUILD_POSITION_LEADER||member->GetPosition()>GUILD_POSITION_SUBLEADER)return fail(errGuildNoRight);
    const auto otherID=Read(p+(operation==582?0:1),4);auto* other=manager.FindGuildByID(otherID);
    if(!other||other==guild||other->GetSvrGroup()!=guild->GetSvrGroup())return fail(errGuildNotFind);
    if(!guild->IsEnemy(otherID)||!other->IsEnemy(guild->GetID()))return fail(errGuildFailed);
    if(guild->GetWarCharacter()!=GUILD_WAR_NONE||other->GetWarCharacter()!=GUILD_WAR_NONE)return fail(errGuildCannotDisbandInWar);
    const auto now=CManageServer::GetInstance().GetGameTime();
    for(auto it=requests.begin();it!=requests.end();)if(it->second<=now)it=requests.erase(it);else ++it;
    if(operation==582) {
        const Key key{otherID,guild->GetID()};
        if(requests.find(key)!=requests.end())return fail(errGuildFailed);
        requests.emplace(key,now+36000);SendGuild(other,1,guild->GetID(),true);return true;
    }
    if(p[0]!=1&&p[0]!=2)return fail(errGuildFailed);
    const Key key{guild->GetID(),otherID};auto it=requests.find(key);
    if(it==requests.end())return fail(errGuildFailed);
    if(p[0]==2&&!manager.DelEnemy(guild->GetID(),otherID))return fail(errGuildFailed);
    requests.erase(it);SendGuild(guild,2,otherID,false);
    if(p[0]==2)SendGuild(other,2,guild->GetID(),false);
    return true;
}
}
