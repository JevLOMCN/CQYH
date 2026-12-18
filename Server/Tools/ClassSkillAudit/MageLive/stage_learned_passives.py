"""Use native learned-event lifecycle for the WS learned-only Mage passive."""
from pathlib import Path
import argparse,hashlib,json,sys
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
from native_config import read_table,write_table

def main():
    p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    file=a.source/'spell.txt';h,rs,enc=read_table(file);changes=[]
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.ID')]!='2738':continue
        equip=h.index('SpellCommonAttribute.OnEquip');learn=h.index('SpellCommonAttribute.OnLearn')
        if row[equip] not in ('','0'):
            assert row[learn] in ('','0',row[equip]),'Unrelated learned registration; review before combining'
            changes.append(dict(id=2738,old_equip=row[equip],old_learn=row[learn],new_learn=row[equip]))
            row[learn]=row[equip];row[equip]='0'
        assert row[learn] not in ('','0') and row[equip]=='0','Missing learned registration'
    write_table(a.output/'spell.txt',h,rs,enc)
    (a.output/'manifest.json').write_text(json.dumps(dict(input_hashes={'spell.txt':hashlib.sha256(file.read_bytes()).hexdigest()},changes=changes,
        basis='Native LearnSpell PushEquippingSpell->OnLearn; RemoveSpell/level upgrade roll back and reapply. Clear OnEquip to avoid duplicate events. WS passive has no usable passive-bar binding.',
        ws_verified=False,gui_verified=False),indent=2),encoding='utf8')
if __name__=='__main__':main()
