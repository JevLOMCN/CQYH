"""Build a source-linked acceptance index from actual completed WS evidence."""
from pathlib import Path
import argparse,datetime,hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from native_config import read_table

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser();p.add_argument('audit',type=Path);p.add_argument('output',type=Path);a=p.parse_args()
    def path(name):return a.audit/(name+'-20261130.json')
    roots={};reports={}
    def report(file):
        if not file.is_file():return None
        data=json.loads(file.read_text(encoding='utf8'));reports[str(file)]=dict(sha256=sha(file),success=data.get('success',False),gs_sha256=data.get('gs_sha256'))
        return data
    def add(ident,*files):
        values=[report(f) for f in files];roots[str(ident)]=dict(success=all(v and v.get('success') for v in values),evidence=[str(f) for f in files])
    attacks=path('mage-attacks-live-2');data=report(attacks)
    if data:
        for case in data['cases']:roots[str(case['skill'])]=dict(success=case['success'],evidence=[str(attacks)])
    add(2530,path('mage-basic-2530-live'))
    add(2532,path('mage-control-2532-live'))
    add(2535,path('mage-control-2535-live'),path('mage-shield-damage-live-2'))
    add(2538,path('mage-control-2538-live'))
    add(2541,path('mage-charm-live-2'))
    add(2547,path('mage-holyword-live'))
    add(2552,path('mage-awakened-2552-live-2'))
    add(2553,path('mage-awakened-2553-live'))
    add(2554,path('mage-blink-r0-live-2'),path('mage-blink-r1-live'),path('mage-blink-r2-live-2'))
    add(2555,path('mage-guard-2555-live-6'))
    add(2556,path('mage-guard-2556-live-5'))
    add(2557,*(path('mage-arcana-r'+str(i)+'-live') for i in range(4)))
    rune_files=[HERE.parent/'Mage'/n for n in ('live-rune1-4.json','live-rune2-3.json','live-rune3-2.json')]
    add(2558,*rune_files)
    rune_hashes={json.loads(f.read_text(encoding='utf8'))['gs_sha256'] for f in rune_files}
    assert len(rune_hashes)==1,'Element rune regression must share the same deployed GS'
    add(2559,*(path('mage-starfall-r'+str(i)+'-live') for i in range(4)))
    add(2738,path('mage-control-2738-live-2'))
    add(2741,path('mage-pet-strength-live'))
    expected={str(r['id']) for r in json.loads((HERE.parent/'Mage/audit.json').read_text(encoding='utf8'))['records'] if r['root']}
    assert set(roots)==expected,(sorted(expected-set(roots)),sorted(set(roots)-expected))
    equipment=report(path('mage-rune-equipment-live'))
    equipment_ok=bool(equipment and equipment['success'] and len(equipment['cases'])==15 and all(c['success'] for c in equipment['cases']))
    player_file=path('mage-starfall-player-resistance-live');player=report(player_file)
    repo=HERE.parents[3];runtime=Path(r'D:\1.05\server-runtime-ws')
    branch=subprocess.check_output(['git','branch','--show-current'],cwd=repo,text=True).strip()
    head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=repo,text=True).strip()
    assert branch=='codex/ws-sync-105'
    setting=runtime/'bin/commonconfig/setting';names=('spell.txt','spell_var.txt','aura.txt','missile.txt','modifier_tree.mdf','npc.txt','new_ai.txt','rune.txt')
    result=dict(created_at=datetime.datetime.now().astimezone().isoformat(),branch=branch,head=head,
        current_gs_sha256=sha(runtime/'bin/gameserver/gameserver64_d.exe'),current_gate_sha256=sha(runtime/'bin/gateserver/gateserver64_d.exe'),
        current_config_sha256={n:sha(setting/n) for n in names},mdf_nodes=struct.unpack_from('<i',(setting/'modifier_tree.mdf').read_bytes(),8)[0],
        roots=roots,root_count=len(roots),all_roots_exercised=all(v['success'] for v in roots.values()),physical_rune_save_matrix_verified=equipment_ok,
        element_runes_same_gs=True,player_starfall_verified=bool(player and player.get('success')),reports=reports,gui_verified=False,
        bounds=['Root coverage means the listed ordinary WS behavior and cases, not an exhaustive all-level/all-rune Cartesian test.',
                '2557 magic-accuracy numerical effect has no verified authored value; physical accuracy was not substituted.',
                '15 appended RuneID identities use explicit0 issuance weights; equipment/save success is not reroll acquisition.',
                'Guard2h/maxgrowth7 and ice188ms/speed3frames are disclosed native reconstructions.',
                'Pet logout follows the existing zero offline-grace/reference policy; ordinary map following and skillbook saving verified separately.',
                'Current public sources additionally contain a separately staged Talent integration; the running binary is identified by SHA, not HEAD alone.'])
    a.output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps({k:result[k] for k in ('root_count','all_roots_exercised','physical_rune_save_matrix_verified','player_starfall_verified','gui_verified')}))
    return 0 if result['all_roots_exercised'] and equipment_ok else 1
if __name__=='__main__':sys.exit(main())
