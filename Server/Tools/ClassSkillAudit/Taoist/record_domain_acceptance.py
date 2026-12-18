"""Record verified deployment and freeze hashes for the next window owner."""
from pathlib import Path
import hashlib,json,datetime
BASE=Path(__file__).resolve().parent
REPO=BASE.parents[3]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
result=json.loads((BASE/'live-3022-domain-2.json').read_text(encoding='utf-8'))
assert result['success'] and not result['gui_verified']
manifest_path=BASE/'deployment-core-20261130-194341/manifest.json'
manifest=json.loads(manifest_path.read_text(encoding='utf-8'))
for row in manifest['records']:
    assert sha(Path(row['target']))==row['candidate_sha256'],row['target']
manifest.update(status='ready-ws-verified',ws_verified=True,ws_evidence=str(BASE/'live-3022-domain-2.json'),scope='3022 common core-pet passive and capacity only; Rune1/Rune2 special effects excluded')
manifest_path.write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
paths=[REPO/'Server/NewServer/inc/gameworld/taoist_skills.h',REPO/'Server/NewServer/src/gameworld/object/taoist_skills.cpp']
paths += [BASE/name for name in ('PUBLIC_DOMAIN_INTEGRATION.patch','stage_domain.py','build_candidate.py','live-3022-domain-2.json')]
paths += [Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting')/name for name in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','taoist_moon.txt','taoist_domain.txt')]
out={'recorded_at':datetime.datetime.now().isoformat(),'branch':'codex/ws-sync-105','head':'3e2466547512f7e51dc7f89963606a58be16851b','gs_pid':19044,'gate_pid':23904,'active_ws':False,'gui_verified':False,'files':{str(p):sha(p) for p in paths},'deployment':manifest}
(BASE/'CURRENT_RUNTIME_HANDOFF.json').write_text(json.dumps(out,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps({'files':len(paths),'ws_verified':True}))
