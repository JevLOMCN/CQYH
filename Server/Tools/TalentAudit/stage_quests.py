"""Stage the eight WS-authored talent quests against runtime, preserving every old row."""
from pathlib import Path
import sys,json
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import sync_basics as b,ws_settings_sync as c
from append_records import append_records
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
runtime=Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting');file=runtime/'quest.txt';raw=file.read_bytes();h,p,rows,enc=b.load(raw);old_count=len(rows)
client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/quest.txt');keys=c.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None);text,_,_=c.source_text(client.read_bytes(),keys);source=b.load(text.encode('utf-8-sig'))[2]
target={str(i) for i in range(2039,2047)};by={r['QuestTempID']:r for r in rows};added=[]
for r in source:
 key=r['QuestTempID']
 if key not in target:continue
 if key in by:continue
 new={field:r.get(field,'') for field in h};new['AfterCompleteScriptName']='';new['AbandonScriptName']='';assert int(new['ClassLimit'])==7,key
 rows.append(new);by[key]=new;added.append(key)
assert target<=set(by)
for key in target:
 for field in ('PreQuestTempID1','PreQuestTempID2'):
  parent=by[key].get(field,'');assert parent in ('','0') or parent in by,(key,field,parent)
candidate=append_records(raw,h,rows[old_count:]);(out/'quest.txt').write_bytes(candidate)
import ws_quest_teleport_index as teleport
derived=out/'ws_quest_teleports.txt';old_derived=runtime/'ws_quest_teleports.txt'
teleport.build(client,out/'quest.txt',derived,Path('D:/客户端加解密/keys/ws_pos_tables.bin'),out/'quest-teleport-report.json')
old_rows={s for s in old_derived.read_text(encoding='ascii').splitlines() if s and not s.startswith('#')}
new_rows={s for s in derived.read_text(encoding='ascii').splitlines() if s and not s.startswith('#')}
assert old_rows<=new_rows,'Existing quest teleport data changed'
report={'runtime_baseline':str(file),'before_sha256':c.sha(raw),'candidate_sha256':c.sha(candidate),'added':added,'existing_rows_unchanged':True,'deployed':False,'client_source_sha256':c.sha(client.read_bytes()),'class_limit_7':'native unrestricted; clsPlayerEnd=7','activation_callback':'native completed-quest hook, no invented Lua script'}
report['teleport_before']=c.sha(old_derived.read_bytes());report['teleport_after']=c.sha(derived.read_bytes())
(out/'quest-manifest.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report))
