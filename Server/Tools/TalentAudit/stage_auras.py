"""Append only talent status metadata; gameplay is implemented by the role talent module."""
from pathlib import Path
import sys,json
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import sync_basics as b,ws_settings_sync as c
from append_records import append_records
audit=Path(sys.argv[1]);out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
ref=json.loads((audit/'transitive-buffs.json').read_text(encoding='utf-8'));runtime=Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting');raw=(runtime/'aura.txt').read_bytes();h,p,rows,enc=b.load(raw);old={r['TemplateID']:r for r in rows}
client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt');keys=c.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None);text,_,_=c.source_text(client.read_bytes(),keys);source={r['TemplateID']:r for r in b.load(text.encode('utf-8-sig'))[2]};added=[];missing=[]
old_count=len(rows);direct=set(json.loads((audit/'reference-buffs.json').read_text(encoding='utf-8')))
for id,d in sorted(ref.items(),key=lambda r:int(r[0])):
 if id in old:continue
 if id not in source:missing.append(id);continue
 r={k:source[id].get(k,'0') or '0' for k in h}
 # Keep every talent state in its own native group. Cross-slot client groups
 # overlap; the module explicitly removes the replaced slot's owned states.
 r.update(Group=id,Category='1',Type='0',CanDispel='0',CanCancel='0',HiddenToClient='0',HiddenToSelf='0',SaveToDB='0',RemoveWhenDead='1',Interval='0',Delay='0',OnAppendID='0',OnRemoveID='0',OnTimeupID='0',OnDispelID='0',BeforeStackID='0',AfterStackID='0',TrigOnRemoveWhenTimeup='0',TrigOnRemoveWhenDispel='0',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',StackSameGroupSameCaster='3',StackSameGroupDiffCaster='3')
 r['RemoveWhenDead']='1' if d.get('角色死亡消失',False) else '0'
 for k in h:
  if k.startswith(('ExDelay','OnEx')):r[k]='0'
 if id in direct:r['Eternal']='1'
 else:r['Eternal']='0';r['Duration']=str(d.get('Buff持续时间',int(source[id].get('Duration') or 0)));r['SaveToDB']='0' if d.get('角色下线消失',False) else '1'
 rows.append(r);added.append(id)
assert not missing,missing
candidate=append_records(raw,h,rows[old_count:]);(out/'aura.txt').write_bytes(candidate)
report={'input':str(runtime/'aura.txt'),'before':c.sha(raw),'after':c.sha(candidate),'added':added,'existing_rows_unchanged':True,'modifier_tree_unchanged':True,'status_metadata_only':True,'gameplay':'CWsTalent real attribute/resource/damage lifecycle callbacks; no duplicate OnAppend attributes','deployed':False}
(out/'aura-manifest.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps({'added':len(added),'candidate_sha256':report['after']}))
