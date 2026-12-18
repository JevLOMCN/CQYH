"""Complete declaration inscription stats and Chase speed with safe rollback."""
from pathlib import Path
import hashlib,json
from catalog import ROOT
from native_config import Modifiers,read_table,write_table
from stage_rogue_hunt import OWNERS,TARGETS,COUNTERS
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-hunt-stats-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Rogue_HuntStats')
    h,rs,e=read_table(setting/'spell.txt')
    for r in rs:
        if len(r)>=len(h) and r[h.index('SpellCommonAttribute.ID')]=='1548':
            rune=int(r[h.index('SpellCommonAttribute.RuneSlotID')])
            root=tree.chain([*[node(0,60,(aid,0,0)) for aid in (*OWNERS,*COUNTERS)],node(0,268,(1548,0,0)),node(0,9,(TARGETS[rune],0,10100))])
            r[h.index('SpellCommonAttribute.OnCast')]=str(root)
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt')
    for r in rs:
        if len(r)<len(h):continue
        sid=r[h.index('TemplateID')]
        if sid not in ('15400','15442','15430'):continue
        attrs=(12,13) if sid=='15400' else (20,) if sid=='15442' else (21,)
        old=int(r[h.index('OnAppendID')])
        root=tree.chain([*[node(0,1,(a,(1,'X1'),0)) for a in attrs],node(0,1,(18,-63,0)),node(0,1,(19,-63,0)),old])
        r[h.index('OnAppendID')]=str(root)
    existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    for sid,duration in ((49162,1000),(49163,3000)):
        assert str(sid) not in existing
        row={k:'0' for k in h}
        row.update(TemplateID=str(sid),Group='49162',Category='1',Type='0',Duration=str(duration),Interval='0',Delay='0',OnAppendID=str(tree.chain([node(0,1,(18,(1,'X1'),0)),node(0,1,(19,(1,'X1'),0))])),OnRemoveID='0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',StackSameGroupSameCaster='1')
        # Server-only bookkeeping: real attribute77 provides movement speed;
        # do not borrow another visual asset or advertise a fake icon.
        if 'Index' in row:row['Index']=''
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,
      'basis':'Rune1Stab lower/upper, rune2Accuracy, rune3Agility each +rank+1; all3inscriptions walk/run faster1frame while own declaration active. These stat quantities and1frame are explicit conservative reconstruction: current C#Buff has no stated stat magnitude. Owner aura snapshotX1stores stat while damage still reads original learned spell. Native rune2rank3SelfCD20svsbase30s preserved. Chase own marked hit grants extra1frame1s; finisher removes short and grants2frames3s. Long3s matches actualWSX6=3000, short1s/extra frame magnitudes explicit reconstruction. Server-only49162/63 no borrowed icon; native rollback snapshot restores speed on expiry/death. Existing ownership/counters/damage and target-death cleanup retained.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
