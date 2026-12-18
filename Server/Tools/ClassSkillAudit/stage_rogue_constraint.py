"""Turn actual Restraint15336 into six-skill-triggered paralysis15337."""
from pathlib import Path
import hashlib,json
from catalog import ROOT
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')

def main():
    setting=ROOT/'setting';out=BASE/'rogue-constraint-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(setting/'modifier_tree.mdf')
    walk=tree.node(0,71,(0,0,0),'Rogue_Constraint_WalkOnly')
    h,rs,e=read_table(setting/'aura.txt');found=[]
    for r in rs:
        if len(r)>=len(h) and r[h.index('TemplateID')]=='15337':
            for k,v in {'Duration':'6000','Type':'0','OnAppendID':str(walk),'RemoveWhenDead':'1','SaveToDB':'0'}.items():r[h.index(k)]=v
            found.append(r[h.index('TemplateID')])
    assert found==['15337']
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('aura.txt','modifier_tree.mdf')},'nodes':tree.added,
      'basis':'Actual WS RuneDescription explicitly lists2046/1536/1202/1035/3018/2532. Accepted normal cast with15336 from a present poisoner appends15337six seconds with original caster/rank. While15337active only these six spellIDs are rejected before allocation/cost/cooldown; ordinary attacks and other skills remain legal. Char71walk-only uses native rollback and aura duration, not stun-all-skills. A departed source cannot append a native aura and is not reassigned to victim.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
