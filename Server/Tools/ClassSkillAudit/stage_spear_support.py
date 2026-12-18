"""Spirit-based realm buff, Roar proper damage/runes and awakened damage."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'spear-support-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Spear_Support')
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h):continue
        sid=row[h.index('SpellCommonAttribute.ID')];values={}
        if sid=='1207':values={'OnCast':node(0,268,(1207,0,0)),'LockType':0,'RangeType':7,'RangeParam1':5,'TargetObjectType':1,'TargetRelationship':3,'MaxTargetCount':25,'OnExCast1':0}
        elif sid=='1218':values={'OnCast':node(0,268,(1218,0,0)),'BeforeEffect':node(1,141,(1218,0,0)),'AfterEffect':node(1,141,(1218,1,0)),'LockType':1,'RangeType':0,'MaxGrids':10,'MaxDistance':1280,'MaxTargetCount':1,'IgnoreClientTarget':0,'AttackType':1,'JudgeType':1,'HardTimeAffectedByCharLevel':0}
        elif sid in ('1216','1217'):values={'BeforeEffect':node(1,1,(0,(1,'X1'),0)),'HardTimeAffectedByCharLevel':0}
        for k,v in values.items():row[h.index('SpellCommonAttribute.'+k)]=str(v)
        if values:changes.append((sid,row[h.index('SpellCommonAttribute.RuneSlotID')],values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    for sid in (12070,12071,12180,12181,12182):
        assert str(sid) not in existing
        src=client[str(sid)];row={k:src.get(k,'0') or '0' for k in h};append=after=0
        if sid==12070:append=node(0,1,(32,(1,'X1'),0))
        elif sid==12071:append=node(0,1,(3,(1,'X1'),0))
        elif sid==12181:after=tree.chain([node(0,4,(3,0,0)),node(0,4,(32,0,0))])
        elif sid==12182:append=tree.chain([node(0,1,(18,(1,'X1'),0)),node(0,1,(19,(2,'X2'),0))])
        row.update(TemplateID=str(sid),Group=str(sid),Category='2' if sid in (12180,12182) else '1',Type='0',Duration='18000' if sid in (12070,12071) else '6000' if sid==12181 else '2000' if sid in (12180,12182) else '5000',Interval='1000' if sid==12181 else '0',Delay='3000' if sid==12181 else '0',OnAppendID=str(append),AfterStackID=str(after),OnRemoveID='0',OnTimeupID=str(node(0,268,(12181,0,0))) if sid==12181 else '0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='4' if sid==12181 else '1',StackSameIdSameCaster='2' if sid==12181 else '1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        if sid==12181:row.update(EffectValue='0',EffectValueX='1',EffectPct='0',EffectPctX='0')
        rs.append([row[k] for k in h])
    assert 'AfterStackID' in h
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changes,
      'basis':'1207actual roles/allies5x5 scan, FuryHoly12070orRoamingMaxPhyDef12071 amounts3/5/7/10 and15s+rank1s C#; rune1self nativeX2=120 interpreted120percent explicitreconstruction; rune2ordinarywildNPCquality<6stun3s. Roar1218proper target and private perbullet nativeflat/coef, RoamingNPC uses native enhancedcoef, far-rune nativeflat brackets3/6grids explicitreconstruction. Furyinscribed slow snapshots30percent walk/run (rune1nativeX4percent/nativeX3duration; othersreference2s); actual12180two-second repeatedRoar protection50percent afterdefense. Rune2self12181nativeX3stackcount1..4andX6totalHoly/MaxPhyDef, three-second full then1stack/second actual rollback; integer perstack reconstruction. Awakened1216/17missingBeforeEffectnow nativeX1coef ; clienthasno12160/12170aura so no inventedFX, existing timing/cost/CD retained, no new qualification. Steed earlyexit now reduces originalgroup7aswellasownCD; bound remainingframes avoids unsigned naturalexpiry wrap wrongly reducingCD.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
