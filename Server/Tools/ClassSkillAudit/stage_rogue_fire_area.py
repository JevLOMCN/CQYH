"""Align FireDance damage with its real directional3x5 field visual."""
from pathlib import Path
import hashlib,json
from catalog import ROOT
from native_config import read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-fire-area-candidate';out.mkdir(exist_ok=True)
    h,rs,e=read_table(setting/'spell.txt');changed=[]
    for r in rs:
        if len(r)<len(h) or r[h.index('SpellCommonAttribute.ID')]!='19321':continue
        for k,v in {'RangeType':'13','RangeParam1':'3','RangeParam2':'5','MaxTargetCount':'20','IgnoreDefense':'1'}.items():r[h.index('SpellCommonAttribute.'+k)]=v
        changed.append(r[h.index('SpellCommonAttribute.RuneSlotID')])
    assert changed==['0'],changed
    write_table(out/'spell.txt',h,rs,e)
    manifest={'input_hashes':{'spell.txt':hashlib.sha256((setting/'spell.txt').read_bytes()).hexdigest()},
        'basis':'Real15390 field is offset behind caster and spans directional3x5; Char7 creates one field, not one per placed grid. Ground damage19321 must use corresponding3x5 forward cells rather than a single cell behind caster. Reference19321 custom15-cell pattern/true damage; native directional3x5 approximation retains actualWSX3 coefficient3000 but now bypasses defense like reference damageType7. Exact irregular diagonal pattern and GUI remain outside this numeric reconstruction.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
