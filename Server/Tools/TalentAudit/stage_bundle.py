"""Freeze binaries/four native configs/one quest sidecar, never live services."""
from pathlib import Path
import argparse,hashlib,json,shutil
ap=argparse.ArgumentParser();ap.add_argument('audit',type=Path);ap.add_argument('output',type=Path);ap.add_argument('--gs',type=Path,required=True);ap.add_argument('--gate',type=Path,required=True);a=ap.parse_args()
runtime=Path('D:/1.05/server-runtime-ws');a.output.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
quest=json.loads((a.audit/'quest-candidate/quest-manifest.json').read_text(encoding='utf-8'))
aura=json.loads((a.audit/'aura-candidate/aura-manifest.json').read_text(encoding='utf-8'))
npc=json.loads((a.audit/'npc-candidate/npc-manifest.json').read_text(encoding='utf-8'))
rows=[('quest.txt',a.audit/'quest-candidate/quest.txt',runtime/'bin/commonconfig/setting/quest.txt',quest['before_sha256']),('aura.txt',a.audit/'aura-candidate/aura.txt',runtime/'bin/commonconfig/setting/aura.txt',aura['before']),('npc.txt',a.audit/'npc-candidate/setting/npc.txt',runtime/'bin/commonconfig/setting/npc.txt',npc['npc_before']),('MirPb01.scn',a.audit/'npc-candidate'/npc['scene_relative'],runtime/'bin/commonconfig'/npc['scene_relative'],npc['scene_before']),('gameserver64_d.exe',a.gs,runtime/'bin/gameserver/gameserver64_d.exe',None),('gateserver64_d.exe',a.gate,runtime/'bin/gateserver/gateserver64_d.exe',None)]
rows.append(('ws_quest_teleports.txt',a.audit/'quest-candidate/ws_quest_teleports.txt',runtime/'bin/commonconfig/setting/ws_quest_teleports.txt',quest['teleport_before']))
rows.append(('new_ai.txt',a.audit/'npc-candidate/setting/new_ai.txt',runtime/'bin/commonconfig/setting/new_ai.txt',npc['ai_before']))
entries=[]
for name,source,target,expected in rows:
 before=sha(target);assert expected is None or before==expected,('stale candidate',name)
 copied=a.output/name;shutil.copy2(source,copied);entries.append(dict(name=name,source=str(copied),target=str(target),before=before,after=sha(copied)))
targets={Path(e['target']).resolve() for e in entries}
unchanged={str(p):sha(p) for p in (runtime/'bin/commonconfig').rglob('*') if p.is_file() and p.resolve() not in targets}
assert len(entries)==8
(a.output/'manifest.json').write_text(json.dumps(dict(entries=entries,unchanged=unchanged,deployed=False,role_tail='versioned84bytes; retain post-deploy role backups before old-binary rollback'),indent=2),encoding='utf-8')
print(json.dumps({'files':len(entries),'protected_config_files':len(unchanged),'deployed':False}))
