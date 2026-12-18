from pathlib import Path
import sys
d=Path(__file__).resolve().parent
root=Path(sys.argv[1])/'Server/NewServer/src/gameworld'
dest=Path(sys.argv[2])/'Server/NewServer/src/gameworld'
changes={}
def hook(file,a,b):
 p=root/file
 x=changes.get(file,p.read_bytes())
 assert x.count(a.encode())==1,(p,a)
 changes[file]=x.replace(a.encode(),b.encode())
s='object/ws_rift_service.cpp'
h='object/ws_rift_host.inc'
g='object/ws_guild_events.inc'
i='message/item_handler.cpp'
hook(s,'#include "ws_rift_host.inc"','''namespace guild_week {void Record(CRole*,int);void Died(CNpc*,CRole*);}
#include "ws_rift_host.inc"
#include "ws_guild_week.inc"''')
hook(s,'    if(auto* root=guild_events::Dialog','    if(auto* root=guild_week::Dialog(role,npc,storage))return root;\n    if(auto* root=guild_events::Dialog')
hook(s,'    if(guild_events::Select','    if(guild_week::Select(role,npc,option,result))return true;\n    if(guild_events::Select')
hook(g,'r->SetVariable(1950,CalendarDay()*100+Count(r)+1);','r->SetVariable(1950,CalendarDay()*100+Count(r)+1);guild_week::Record(r,553);')
a='void RoleEntered(CRole* role,CScene* scene){'
hook(h,a,a+'\n if(scene&&scene->GetSceneTempID()==228&&role&&role->GetGuildID()==scene->GetSceneID()){auto* g=guild_events::Home(role);if(g&&g->GetVariable(110)>guild_events::Now())guild_week::Record(role,554);}')
a='void NpcDied(CNpc* npc,CRole* killer,int cause){'
hook(h,a,a+'\n if(cause!=cdrSuicide)guild_week::Died(npc,killer);')
hook(i,'void CCliMessageHandler::OnRuneItem(', 'namespace cqyh::rift::guild_week {void Rune(CRole*);}\nvoid CCliMessageHandler::OnRuneItem(')
a='INT32 err = poRole->GetItemBag()->RuneItem(pMsg->byWeaponConSlot, pMsg->byWeaponItemSlot, pMsg->nRuneItemID);'
hook(i,a,a+'\n#ifndef _ROBOT\n    if(err==errSuccess)cqyh::rift::guild_week::Rune(poRole);\n#endif')
changes['object/ws_guild_week.inc']=(d/'ws_guild_week.inc').read_bytes()
for file,data in changes.items():
 p=dest/file
 p.parent.mkdir(parents=True,exist_ok=True)
 p.write_bytes(data)
