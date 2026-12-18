"""Give the damaging Burst variant the actual physical attack/judgment profile."""
from pathlib import Path
import hashlib,json,shutil
from native_config import Modifiers,read_table,write_table
from catalog import ROOT
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    out=BASE/'rogue-smoke-burst-candidate';out.mkdir(exist_ok=True);setting=ROOT/'setting'
    names=('spell.txt','spell_var.txt','aura.txt','missile.txt','modifier_tree.mdf')
    for name in names:shutil.copy2(setting/name,out/name)
    tree=Modifiers(setting/'modifier_tree.mdf')
    scan=tree.node(0,70,name='Rogue_BurstScan');damage=tree.node(0,6,name='Rogue_BurstDamage');cloud=tree.node(0,7,(15424,0,0),'Rogue_BurstCloud')
    root=tree.chain([scan,damage,cloud])
    h,rs,e=read_table(setting/'spell.txt');changed=[]
    for row in rs:
        if len(row)>=len(h) and row[h.index('SpellCommonAttribute.ID')]=='1542' and row[h.index('SpellCommonAttribute.RuneSlotID')]=='4':
            for field,value in [('AttackType','4'),('JudgeType','1'),('OnCast',str(root))]:
                i=h.index('SpellCommonAttribute.'+field);changed.append((field,row[i],value));row[i]=value
    assert len(changed)==3;write_table(out/'spell.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    (out/'manifest.json').write_text(json.dumps({'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in names},'changes':changed,'nodes':tree.added,'basis':'Only Burst deals root damage; other Smoke variants remain auxiliary. Physical4/judgment1 plus a real scan70->damage6->cloud7 graph. Global node103 is scan70->damage6; function103 is unrelated aura-caster break and must not be confused with a node index.'},indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
