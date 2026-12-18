"""Finite Army Soul attacks on main target; Steed natural-exit trigger fix."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'spear-army-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Spear_Army')
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h) or not row[h.index('SpellCommonAttribute.ID')].isdigit():continue
        sid=int(row[h.index('SpellCommonAttribute.ID')]);values={}
        if sid==1214:values={'OnCast':node(0,268,(1214,0,0)),'LockType':0,'TargetObjectType':1,'TargetRelationship':1}
        elif 12140<=sid<=12144:
            values={'CanEquip':0,'OnCast':103,'BeforeEffect':node(1,1,(0,(1,'X1'),0)) if sid==12144 else node(1,1,((2,'X2'),(1,'X1'),0)),'AfterEffect':0,
                    'OnExCast1':0,'ExCastTime1':0,'TrigEvent':0,'LockType':1,'RangeType':0,'MaxTargetCount':1,'MaxGrids':8,'MaxDistance':1024,
                    'TargetObjectType':3,'TargetRelationship':4,'AttackType':1,'JudgeType':1,'SelfCoolDown':0,'GroupCoolDown':'','InitialCostValue':0,'InitialCostValuePct':0,'IgnoreDefense':1 if sid==12144 else 0}
        for k,v in values.items():row[h.index('SpellCommonAttribute.'+k)]=str(v)
        if values:changes.append((sid,values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    for row in rs:
        if len(row)>=len(h) and row[h.index('TemplateID')] in ('12120','12121','12122'):row[h.index('TrigOnRemoveWhenTimeup')]='1'
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    for sid in range(12140,12144):
        assert str(sid) not in existing
        src=client[str(sid)];row={k:src.get(k,'0') or '0' for k in h}
        append=node(0,14,(10,node(1,141,(1214,0,0)),0))
        row.update(TemplateID=str(sid),Group='1214',Category='1',Type='0',Duration='25000' if sid==12141 else '20000',Interval='0',Delay='0',OnAppendID=str(append),OnRemoveID='0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='12',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changes,
      'basis':'ArmySoul reference is own12140..43 finite stack aura and triggered real12140..43skill, not an autonomous NPC. WSX1=8/12actual attacks, X2=20/25s. Actual positive normal1200/Sweep1600/01 settlements trigger only main uploaded target (ground-target fallback one event/frame), one stack consumed, native childX2flat+X1coefficient. TrigEvent0prevents recursion, no external free child unlocked. BloodExplosion only own five-stack12050/51consumed and real12144nativeX1coefficient true damage; numerical difference from originalreference explicit. ThousandArmy nativeX3chance reduces only own1214and actual authoredgroupCD2s; no probability strengthening. Steed test exposed missing TrigOnRemoveWhenTimeup flag: actual naturalexpiry skips OnRemove unless flag1, now set only12120/21/22. OtherRemovalbehaviors unchanged.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
