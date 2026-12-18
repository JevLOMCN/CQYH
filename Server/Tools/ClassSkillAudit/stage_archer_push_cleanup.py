"""Remove a legacy pre-damage push that bypasses the real rune/immunity chain."""
from pathlib import Path
import hashlib,json,shutil
from native_config import Modifiers,read_table,write_table
from catalog import ROOT

def main():
    base=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
    out=base/'archer-push-candidate';out.mkdir(exist_ok=True)
    setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    basic=tree.node(1,1,(0,10000,0),'Archer_PushDamageOnly')
    bonus=tree.node(1,1,((2,'X2'),10000,0),'Archer_PushRuneDamageOnly')
    h,rs,enc=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.ID')]!='2046':continue
        rune=int(row[h.index('SpellCommonAttribute.RuneSlotID')])
        col=h.index('SpellCommonAttribute.BeforeEffect');before=row[col]
        row[col]=str(bonus if rune==1 else basic)
        changes.append({'rune':rune,'before_damage_node':before,'after_damage_node':row[col]})
    assert len(changes)==4
    write_table(out/'spell.txt',h,rs,enc);tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','aura.txt','missile.txt'):shutil.copy2(setting/name,out/name)
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in ('spell.txt','spell_var.txt','aura.txt','missile.txt','modifier_tree.mdf')},
        'nodes':tree.added,'changes':changes,'basis':'Legacy16934->16935 performs an unconditional pre-damage300cm push. It bypasses20462 and leaves target already moving when the new AfterEffect push runs, preventing its success-only rune/immunity effects. Use damage-only BeforeEffect for every variant; preserve AfterEffect, rootX1 grid distance, normal damage coefficient and rune1X2 flat bonus. No other skill or legacy MDF byte changed.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    print(out)
if __name__=='__main__':main()
