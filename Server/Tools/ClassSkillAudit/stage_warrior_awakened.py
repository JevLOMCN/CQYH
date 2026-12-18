"""Restore actual Warrior awakened damage before the spell instance expires."""
from pathlib import Path
import hashlib,json
from catalog import ROOT
from native_config import Modifiers,read_table,write_table

def main():
    setting=ROOT/'setting';out=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\warrior-awakened-candidate');out.mkdir(exist_ok=True)
    tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Warrior_Awakened')
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for r in rs:
        if len(r)<len(h):continue
        sid=r[h.index('SpellCommonAttribute.ID')];values={}
        if sid in ('1044','1045'):
            assert r[h.index('SpellCommonAttribute.OnExCast1')]=='0'
            attack=103 if sid=='1044' else tree.chain([node(0,70),node(0,6),node(0,27,(10450,0,0))])
            values={'OnExCast1':attack,'BeforeEffect':node(1,1,(0,(1,'X1'),0)),'HardTime':1500,'HardTimeAffectedByCharLevel':0}
        elif sid=='10450':
            # Reference projection is a real skill effect notification, not a
            # separately invented NPC. Keep its original WS resource Index.
            values={'LockType':4,'TargetObjectType':1,'TargetRelationship':1,'MaxTargetCount':1,'OnCast':0,'OnExCast1':0}
        for k,v in values.items():r[h.index('SpellCommonAttribute.'+k)]=str(v)
        if values:changes.append((sid,values))
    assert len(changes)==3;write_table(out/'spell.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    (out/'manifest.json').write_text(json.dumps({'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changes,'basis':'Actual WS1044/1045notification-only baseline; attacks were absent and original1438/800ms attack times exceeded1000/750ms hard lifetime. Attach actual scan+damage, preserve nativeX1=.8/.9 rather than overwrite with C#2.5/3.0, preserve original WS1438/800ms impact timing and300000msCD.1500ms life matches reference final phase and covers both impacts; disable old level-based shortening.1045sends actual10450projection effect via native CastInstantSpell; keep resourceIndex and no fake NPC. Own test roles may learn existing awakening templates, no real qualification/autolearn changes. Pending WS/GUI false.'},indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
