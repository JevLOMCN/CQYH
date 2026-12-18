"""Restore current WS explicit Spirit Beast25% / Dragon Sword100% inputs."""
from pathlib import Path
import argparse,hashlib,json,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from native_config import read_table,write_table
def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(exist_ok=True)
    audit=json.loads((BASE/'audit/roots.json').read_text(encoding='utf-8'));client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/spell.txt')
    assert hashlib.sha256(client.read_bytes()).hexdigest()==audit['client_sha256'],'Current WS root changed; re-audit'
    root=next(r for r in audit['roots'] if r['id']==3008);variant=next(d for d in root['client_variants'] if d.get('SpellCommonAttribute.RuneSlotID')=='3')
    description=variant['ClientCommonAttribute.AbilityDescribe'];assert description.count('25%')==4 and description.count('100%')==4
    h,rs,e=read_table(a.setting/'spell_var.txt');changes=[]
    for r in rs:
        if len(r)<len(h) or r[h.index('ID')]!='3008' or r[h.index('RuneSlotID')]!='3':continue
        assert all(r[h.index(k)]=='' for k in ('Variable2','Value2','Variable3','Value3')),'Existing chance parameters require review'
        for k,v in {'Variable2':'X1','Value2':'2500','Variable3':'X2','Value3':'10000'}.items():r[h.index(k)]=v
        changes.append({'id':3008,'rune':3,'level':int(r[h.index('Level')]),'X1':2500,'X2':10000})
    assert sorted(x['level'] for x in changes)==[0,1,2,3]
    write_table(a.output/'spell_var.txt',h,rs,e)
    manifest={'input_hashes':{'spell_var.txt':hashlib.sha256((a.setting/'spell_var.txt').read_bytes()).hexdigest()},'changes':changes,'client_spell_sha256':audit['client_sha256'],'actual_ws_description':description,'basis':'Current WS explicitly25% all four ranks,100% when Dragon Sword equipped. Authored native1645 chooses X2 with ExFlag19 else X1, Char39 uses RATE_MAX10000; current native X1/X2 were entirely unset, hence zero chance. Restore only these inputs, preserve authored graph, MP, materials, cooldown, timing, templates and other rune rows. No RNG override; C# unconditional Spirit summon is not copied.','gui_verified':False,'ws_verified':False}
    (a.output/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
if __name__=='__main__':main()
