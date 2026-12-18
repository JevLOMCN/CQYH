"""Read-only Green quest differences. Writes this isolated audit directory only."""
from pathlib import Path
import sys,json,collections
HERE=Path(__file__).parent
sys.path.insert(0,'D:/1.05/1.05CQYH/CQYH/Server/Tools/SwvenSettingsSync')
from stage_quest_alignment import keyed,QUEST_KEY
CLIENT=HERE/'current-client';NATIVE=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting')
cp,c=keyed(CLIENT/'quest_green.txt',True,QUEST_KEY);np,n=keyed(NATIVE/'quest.txt',False,QUEST_KEY)
fields=['QuestTempID','QuestName','QuestType','ResetType','StartType','FinishType','StartNPCNew','StartNPCMap','FinishNpcNew','PreQuestTempID1','PreQuestTempID2','MinLevelLimit','MaxLevelLimit','ClassLimit','TalkNpcID','TalkNpcMap','TalkVarID','ExplorVarID','AutoStartNextID','MaxCompleteCount']
interesting=[]
for qid,row in c.items():
 if qid in n:continue
 obj={'id':qid,**{k:row.get(k,'') for k in fields if row.get(k) not in ('','0')}}
 obj['vars']={k:v for k,v in row.items() if v not in ('','0','vtInvalid','0.0') and ('CheckVar' in k or 'VarLimit' in k)}
 obj['rewards']={k:v for k,v in row.items() if v not in ('','0','0.0') and any(x in k.lower() for x in ['reward','exp','money'])}
 obj['targets']={k:v for k,v in row.items() if v not in ('','0','0.0') and any(x in k for x in ['KillNpc','KillGroup','CollectItem','TalkNpc','Explor','StartZone'])}
 interesting.append(obj)
out={'client_sha256':cp['sha256'],'server_sha256':np['sha256'],'client_count':len(c),'server_count':len(n),'missing_count':len(interesting),'missing':interesting}
(HERE/'MISSING_GREEN.json').write_text(json.dumps(out,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in out.items() if k!='missing'}))
for o in interesting:
 if o['id']<2048 or '引导' in o.get('QuestName',''):print(json.dumps(o,ensure_ascii=True))
