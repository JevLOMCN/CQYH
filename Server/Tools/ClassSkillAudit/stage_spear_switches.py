"""Real spear toggles, learned child chains and one-use readiness gates."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'spear-switches-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Spear_Switch')
    roots={1203:1600,1208:1602,1210:1603,1215:1607};children={1600:(1203,12030,1601),1601:(1203,12031,0),1602:(1208,12080,0),1603:(1210,12100,1604),1604:(1210,12101,0),1607:(1215,12080,0)}
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h) or not row[h.index('SpellCommonAttribute.ID')].isdigit():continue
        sid=int(row[h.index('SpellCommonAttribute.ID')]);values={}
        if sid in roots:values={'NextSpell':roots[sid],'OnCast':node(0,268,(sid,0,0)),'LockType':0,'TargetObjectType':1,'TargetRelationship':1}
        elif sid in children:
            parent,mark,next_id=children[sid]
            cast=node(0,268,(sid,0,0))
            values={'NextSpell':next_id,'SwitchSpell':parent,'CanEquip':0,'CasterCheckNode':node(0,67,(mark,mark,1)),
                    'OnCast':cast,'BeforeEffect':node(1,1,((1,'X1'),(2,'X2'),0)) if sid in (1600,1601) else node(1,1,((2,'X2'),(1,'X1'),0)),
                    'AttackType':1,'JudgeType':1,'HardTimeAffectedByCharLevel':0,'LockType':1,'IgnoreClientTarget':0,'TargetObjectType':3,'TargetRelationship':4}
            if sid in (1602,1603,1604,1607):
                # Consume once at real emission, before damage/Cloud landing;
                # never leave the marker until a later interruptible OnCast.
                damage=int(row[h.index('SpellCommonAttribute.OnExCast1')] or 0)
                assert damage>0
                tree.link(cast,yes=damage)
                values.update(OnCast=0,OnExCast1=cast)
            if sid in (1603,1604):values.update(MaxGrids=5 if sid==1603 else 1,MaxDistance=640 if sid==1603 else 128,RangeType=7,RangeParam1=3,MaxTargetCount=9)
        for k,v in values.items():row[h.index('SpellCommonAttribute.'+k)]=str(v)
        if values:changes.append((sid,row[h.index('SpellCommonAttribute.RuneSlotID')],values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    for sid,ms in ((12030,7200000),(12031,3000),(12080,15000),(12100,15000),(12101,15000)):
        assert str(sid) not in existing
        src=client[str(sid)];row={k:src.get(k,'0') or '0' for k in h}
        row.update(TemplateID=str(sid),Group=str(sid),Category='1',Type='0',Duration=str(ms),Interval='0',Delay='0',OnAppendID='0',OnRemoveID='0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changes,
        'basis':'Reference B00 is true mark toggle, not empty subspell notification. Sweep2h,secondphase3s,DragonLance/Cloud15s reference durations. Actual learned child chain, private parent rune selection, aura guard before cost, normal1200 substitutes only own ready child. Sweep consumes native8MP per actual attack; charged modes retain native parent cost/CD and free child. Children now bind actual native flat/coefficient variables. Cloud chooses Fury5grid or normal1grid, legal target-neighbor BlinkTo preserves landing occupancy; consumes mark and recenters scanner only on successful arrival. Rune secondary effects, extra damage/stun/fields and complete toggle failure/cost boundaries remain pending; no fake instantaneous damage on enabling toggle.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
