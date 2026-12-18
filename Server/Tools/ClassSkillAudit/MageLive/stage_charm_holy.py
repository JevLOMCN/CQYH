"""Connect existing Charm/Holy Word control trees to a real target bullet."""
from pathlib import Path
import argparse,hashlib,json,sys
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
from native_config import Modifiers,read_table,write_table

def main():
    p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    tree=Modifiers(a.source/'modifier_tree.mdf');node=tree.node(0,159,(0,0,0),'Mage_Charm_Holy_EmptyTarget');h,rs,e=read_table(a.source/'spell.txt');changes=[]
    for row in rs:
        d=dict(zip(h,row));sid=d.get('SpellCommonAttribute.ID')
        if sid not in ('2541','2547'):continue
        if any(d.get('SpellCommonAttribute.OnExCast'+str(i),'0') not in ('','0') for i in range(1,9)):continue
        assert d['SpellCommonAttribute.OnCast'] in ('','0') and d['SpellCommonAttribute.BeforeEffect'] not in ('','0')
        idx=h.index('SpellCommonAttribute.OnCast');changes.append(dict(id=sid,rune=d['SpellCommonAttribute.RuneSlotID'],before=row[idx],after=str(node)));row[idx]=str(node)
    assert len(changes)==11,changes
    write_table(a.output/'spell.txt',h,rs,e);tree.write(a.output/'modifier_tree.mdf')
    (a.output/'manifest.json').write_text(json.dumps(dict(input_hashes={n:hashlib.sha256((a.source/n).read_bytes()).hexdigest() for n in ('spell.txt','modifier_tree.mdf')},changes=changes,nodes=tree.added,
        basis='Existing native BeforeEffect probability/species/level/capacity/owner trees were unreachable without any target bullet. Connect a real locked-target betNone using existing Char159; no direct HP, no random or cooldown edits. Charm rune5 already has an Ex chain and is preserved. Holy Word existing25473 damage child and maxHP AfterEffect remain authoritative.',ws_verified=False,gui_verified=False),indent=2),encoding='utf8')
if __name__=='__main__':main()
