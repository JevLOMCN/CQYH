from pathlib import Path
import shutil
def patch(file,*changes):
 s=file.read_text('utf8')
 for a,b in changes:
  if b in s:continue
  assert s.count(a)==1,(file,a)
  s=s.replace(a,b)
 file.write_text(s,'utf8')
def apply(gwobj,msdir):
 d=Path(__file__).resolve().parent
 shutil.copyfile(d/'ws_guild_beast.inc',gwobj/'ws_guild_beast.inc')
 patch(gwobj/'ws_rift_service.cpp',
 ('#include "ws_rift_host.inc"','namespace guild_beast {void Died(CNpc*,CRole*);void Tick(CScene*);}\n#include "ws_rift_host.inc"\n#include "ws_guild_beast.inc"'),
 ('    if(auto* root=guild_events::Dialog','    if(auto* root=guild_beast::Dialog(role,npc,storage))return root;\n    if(auto* root=guild_events::Dialog'),
 ('    if(guild_events::Select','    if(guild_beast::Select(role,npc,option,result))return true;\n    if(guild_events::Select'))
 patch(gwobj/'ws_rift_host.inc',('  guild_events::Tick(scene);','  guild_events::Tick(scene);\n  guild_beast::Tick(scene);'),
 (' if(cause!=cdrSuicide)tomb::Died(npc,killer);',' if(cause!=cdrSuicide)tomb::Died(npc,killer);\n if(cause!=cdrSuicide)guild_beast::Died(npc,killer);'))
 a='    if (pMsg->nReason == 870803'
 patch(msdir/'message_handler_gs.cpp',(a,'''    if (pMsg->nReason == 876399 && pMsg->nResourceType == 2)
    {
        auto* guild=CMsGuildMgr::GetInstance().FindGuildByID(pMsg->dwGuildID);
        if(guild && pMsg->nCount>0 && guild->GetVariable(108)==pMsg->nCount)
            guild->SetVariable(234,pMsg->nCount);
        return;
    }
    if (pMsg->nReason == 876300 && pMsg->nResourceType == 2)
    {
        auto* actor=COnlineRoleDataMgr::GetInstance().FindOnlineRoleByRoleID(pMsg->dwNpcID);
        if(actor && actor->pRoleData && actor->pRoleData->dwGuildID==pMsg->dwGuildID && pMsg->nCount>0)
            OpenGuildActivity(2,actor,pMsg->nChangeType==2,pMsg->nCount);
        return;
    }
'''+a))
 a='    if (type == 3 || type == 4)'
 b='    if (type == 4) poGuild->SetVariable(114, INT32(now));'
 patch(msdir/'ms_guild_handler.cpp',(a,'''    if(type==2){
        LOG_PROCESS_ERROR_RET_CODE(poMember->GetPosition()==GUILD_POSITION_LEADER || poMember->GetPosition()==GUILD_POSITION_SUBLEADER,errGuildNoRight);
        LOG_PROCESS_ERROR_RET_CODE(pstOnlineRole->pRoleData->byLevel>=20 && now>=dwCurrentDayTime+43200 && now<dwCurrentDayTime+82800,errGuildActivityConfigError);
        LOG_PROCESS_ERROR_RET_CODE(poGuild->GetVariable(232)!=week && poGuild->GetVariable(108)<=now,errGuildAcAlreadyOpen);
        int lv=poGuild->GetLevel()>5?5:poGuild->GetLevel();
        if(quotedLevel){
            LOG_PROCESS_ERROR_RET_CODE(quotedLevel>=1 && quotedLevel<=lv,errGuildActivityConfigError);
            lv=quotedLevel;
        }
        cost=*pData;
        cost.nConsumeMoney=(lv+2)*40000*(tide?3:1);
        cost.nConsumeHerb=cost.nConsumeSilver=(lv+1)*10000*(tide?3:1);
        cost.nConsumeWood=cost.nConsumeCrystal=cost.nConsumeHerb*2;
        pData=&cost;
    }
'''+a),(b,'''    if(type==2){
        int rank=quotedLevel?quotedLevel:(poGuild->GetLevel()>5?5:poGuild->GetLevel());
        poGuild->SetVariable(232,week);
        poGuild->SetVariable(233,rank+(tide?5:0));
    }
'''+b))
