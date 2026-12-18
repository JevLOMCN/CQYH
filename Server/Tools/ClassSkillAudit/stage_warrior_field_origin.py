"""Normalize caller+missile offsets; overlay the isolated power-wave candidate."""
from pathlib import Path
import hashlib,json,shutil
from catalog import ROOT
from native_config import Modifiers,read_table,write_table
def main():
    setting=ROOT/'setting';base=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\warrior-power-wave-candidate')
    out=base.parent/'warrior-wave-field-candidate';out.mkdir(exist_ok=True)
    original=json.loads((base/'manifest.json').read_text(encoding='utf8'))
    assert all(hashlib.sha256((setting/name).read_bytes()).hexdigest()==value for name,value in original['input_hashes'].items()),'Stale overlay'
    tree=Modifiers(base/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Warrior_Field_Origin')
    h,rs,e=read_table(base/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.ID')]!='1437':continue
        rune=int(row[h.index('SpellCommonAttribute.RuneSlotID')])
        if rune not in (1,3):continue
        # 10491 adds+1 and10493 adds-2 internally. The call-site offset
        # must compensate these, as base10490already does +1 plus -1.
        missile,offset=(10491,-1) if rune==1 else (10493,2)
        row[h.index('SpellCommonAttribute.OnExCast1')]=str(tree.chain([node(0,70),node(0,6),node(0,7,(missile,0,offset))]))
        changes.append({'rune':rune,'missile':missile,'caller_offset':offset})
    assert len(changes)==2;write_table(out/'spell.txt',h,rs,e)
    shutil.copy2(base/'spell_var.txt',out/'spell_var.txt');tree.write(out/'modifier_tree.mdf')
    (out/'manifest.json').write_text(json.dumps({'input_hashes':original['input_hashes'],'power_wave_basis':original['basis'],'power_wave_nodes':original['nodes'],'field_nodes':tree.added,'changes':changes,'basis':'Thunder r1actual main slow4frames/rollback worked but field never hit adjacent target. Char7caller+missile descriptor bothapplyforwardoffset: r1+1+1=2, r3+1-2=-1while base+1-1=0. Normalize to same caster-origin field by caller -1/+2, preserve actual resource/range/life/interval/child offsets/slow snapshots. Overlay power-wave repair without rewriting base files. Pending actualr1/r3field acceptance;GUI=false.'},indent=2),encoding='utf8');print(out)
if __name__=='__main__':main()
