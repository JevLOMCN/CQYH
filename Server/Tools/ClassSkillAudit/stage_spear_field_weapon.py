"""Match the Cloud field child's weapon condition to its Spear parent."""
from pathlib import Path
import hashlib,json
from catalog import ROOT
from native_config import read_table,write_table

def main():
    source=ROOT/'setting'/'spell.txt';h,rs,e=read_table(source)
    key=h.index('SpellCommonAttribute.ID');weapon=h.index('SpellCommonAttribute.WeaponTypeR')
    parent=next(r[weapon] for r in rs if len(r)>=len(h) and r[key]=='1210');assert parent=='64'
    changed=[]
    for r in rs:
        if len(r)>=len(h) and r[key]=='12103':
            assert r[weapon]=='3';changed.append({'id':12103,'weapon_before':r[weapon],'weapon_after':parent});r[weapon]=parent
    assert len(changed)==1
    out=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\spear-field-weapon-candidate');out.mkdir(exist_ok=True)
    write_table(out/'spell.txt',h,rs,e)
    (out/'manifest.json').write_text(json.dumps({'input_hashes':{'spell.txt':hashlib.sha256(source.read_bytes()).hexdigest()},'changes':changed,'basis':'WS field12100 really appears80frames but no12103cast. Child12103 wrongly requires weapon mask3; actualSpearparent1210requires64. Match child to its actual parent without disabling weapon validation globally; retain originallevel/rune/fielddamage/cost/lifetime and actual clientIndex. Pending real field damage acceptance.'},indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
