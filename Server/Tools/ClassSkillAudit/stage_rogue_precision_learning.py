"""Ensure base Precision learns the hidden child before inscription switching."""
from pathlib import Path
import hashlib,json,shutil
from catalog import ROOT
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-precision-learning-candidate';out.mkdir(exist_ok=True)
    h,rs,e=read_table(setting/'spell.txt')
    for r in rs:
        if len(r)>=len(h):
            if r[h.index('SpellCommonAttribute.ID')]=='1534':r[h.index('SpellCommonAttribute.NextSpell')]='1933'
            elif r[h.index('SpellCommonAttribute.ID')]=='1933':r[h.index('SpellCommonAttribute.HardTimeAffectedByCharLevel')]='0'
    write_table(out/'spell.txt',h,rs,e)
    tree=Modifiers(setting/'modifier_tree.mdf')
    walk=tree.node(1,4,(15331,0,(3,'X3')),'Rogue_KickTargetWalk')
    stone=tree.node(1,4,(49160,0,(3,'X3')),'Rogue_KickTargetStone')
    ordinary=tree.node(1,102,(6,0,0),'Rogue_KickNonElite');tree.link(ordinary,no=stone)
    eligible=tree.node(1,22,(2,4095,0),'Rogue_KickTargetKind');tree.link(eligible,yes=ordinary,no=walk)
    chance=tree.node(1,2,((2,'X2'),0,0),'Rogue_KickProc');tree.link(chance,yes=eligible)
    push=tree.node(1,3,((4,'X4'),3,1),'Rogue_KickPush');tree.link(push,next=chance)
    for r in rs:
        if len(r)>=len(h) and r[h.index('SpellCommonAttribute.ID')]=='1536' and r[h.index('SpellCommonAttribute.RuneSlotID')]=='3':r[h.index('SpellCommonAttribute.AfterEffect')]=str(push)
    write_table(out/'spell.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    names=('spell.txt','spell_var.txt','aura.txt','missile.txt','modifier_tree.mdf')
    for name in names[1:]:
        if name!='modifier_tree.mdf':shutil.copy2(setting/name,out/name)
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in names},'basis':'NextSpell is processed when base1534 is learned, before rune selection. Always learn nonpersistent1933; ownreadyCasterCheck and current1534SwitchSpell still constrain use.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
