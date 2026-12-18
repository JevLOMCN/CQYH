"""Append real-client extra states and connect Spear triggered subspells."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')

def main():
    setting=ROOT/'setting';out=BASE/'spear-runes-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Spear_Runes')
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h):continue
        sid=row[h.index('SpellCommonAttribute.ID')]
        if not sid.isdigit():continue
        rune=int(row[h.index('SpellCommonAttribute.RuneSlotID')] or 0);values={}
        if sid in ('1600','1601'):values={'AfterEffect':node(1,141,(1203,1,0))}
        elif sid=='1204':
            old=int(row[h.index('SpellCommonAttribute.AfterEffect')]);assert old
            values={'AfterEffect':tree.chain([node(1,141,(1204,1,0)),old])}
        elif sid=='1602':
            values={'AfterEffect':node(1,141,(1208,1,0))}
            if rune in (1,3):values.update(RangeType=0,MaxTargetCount=1)
        elif sid=='12080':values={'TrigEvent':0,'BeforeEffect':node(1,1,((2,'X2'),(1,'X1'),0)),'HardTime':0,'LockType':3}
        elif sid in ('1603','1604'):values={'BeforeEffect':node(1,141,(1210,0,0)),'AfterEffect':node(1,141,(1210,1,0))}
        elif sid=='12103':values={'TrigEvent':0,'BeforeEffect':node(1,1,(0,(1,'X1'),0)),'AfterEffect':node(1,141,(12103,1,0)),'HardTime':0,'LockType':3,'WeaponTypeR':64}
        for k,v in values.items():row[h.index('SpellCommonAttribute.'+k)]=str(v)
        if values:changes.append((sid,rune,values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'missile.txt')
    found=False
    for row in rs:
        if len(row)>=len(h) and row[h.index('ID')]=='12100':
            for k,v in {'VOffsetGrids':0,'Delay':1000,'Interval':2000,'OnTimeupID':node(2,1,(12103,0,0))}.items():
                assert k in h,k;row[h.index(k)]=str(v)
            found=True
    assert found;write_table(out/'missile.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    for sid in (12032,12033,12045,12103):
        assert str(sid) not in existing and str(sid) in client,str(sid)
        row={k:client[str(sid)].get(k,'0') or '0' for k in h};append=0
        if sid==12045:append=tree.chain([node(0,1,(18,-188,0)),node(0,1,(19,-188,0))])
        elif sid==12103:append=node(0,1,(21,(1,'X1'),0))
        row.update(TemplateID=str(sid),Group=str(sid),Category='1' if sid==12045 else '2',Type='0',Duration='5000',Interval='1000' if sid==12032 else '0',Delay='1000' if sid==12032 else '0',OnAppendID=str(append),OnTimeupID=str(node(0,63)) if sid==12032 else '0',OnRemoveID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='3' if sid in (12032,12103) else '1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        if sid==12032:row.update(EffectValue='0',EffectValueX='1',EffectPct='0',EffectPctX='0',IgnoreDefense='1',AttackType='1')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','missile.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changes,
      'basis':'Sweep bleed natural native childX5 chance, X3 per-second flat/5s; vulnerability ordinary wild NPCs only, X3 interpreted percent/5s explicitly reconstructed. Thrust Wind3frames speed on actual hit, nativeX3 duration. Dragon rune1 single-target with real own wound, rune3 real12080target-centered3x3 child nativeX2flat+X1coef/no recursive event. Cloud real12100landingfield using original clientIndex/5s/1s delay/2s interval, actual12103damage nativeX1coef and2s3frame slow; field offsets0to align actuallanding. Cloud roaming uses nativeX3NPCflat and ordinarywildNPC3s paralysis; chaosrune actual12103aura -rank+2 agility/5s snapshot/clamp/rollback. Existing rune3HardTime700ms retained (already differs from875ms). Realm stun scanner now sets actualTargetPt. No player dodge exemption, no new skill slots/unlock or fake entities. Pending WS acceptance and GUI false.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
