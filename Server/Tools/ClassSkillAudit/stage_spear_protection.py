"""Actual crystal armor shield and close physical parry, native WS amounts."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'spear-protection-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Spear_Protection')
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h):continue
        sid=row[h.index('SpellCommonAttribute.ID')]
        if sid not in ('1209','1213'):continue
        values={'OnCast':node(0,268,(int(sid),0,0)),'LockType':0,'TargetObjectType':1,'TargetRelationship':1}
        for k,v in values.items():row[h.index('SpellCommonAttribute.'+k)]=str(v)
        changes.append((sid,row[h.index('SpellCommonAttribute.RuneSlotID')],values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    for sid in (*range(12090,12094),*range(12130,12134)):
        assert str(sid) not in existing
        src=client[str(sid)];row={k:src.get(k,'0') or '0' for k in h}
        armor=sid<12100;append=node(0,24,(0,(4,'X4'),0)) if armor else node(0,1,(22,(3,'X3'),0)) if sid==12133 else 0
        row.update(TemplateID=str(sid),Group='1209' if armor else '1213',Category='1',Type='0',Duration='9000' if sid==12091 else '6000' if armor else '8000',Interval='250' if armor else '0',Delay='250' if armor else '0',OnAppendID=str(append),OnRemoveID='0',OnTimeupID=str(node(0,25)) if armor else '0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changes,
      'basis':'1209real native absorption shield X2+half maxphysicalattack, rune2 doubles Attack contribution as explicit reconstruction; snapshots inX4. NativeX1duration6/9seconds, NPCwildonly X3 reduction40/65percent before native absorption. Uses existing native shield accounting and depletion check, not invincibility. 1213native8seconds, actual closephysical1/stab4 damage multiplied remainingX2=60/40percent; excludes ranged and magic. Rune2actualparryhealX3=45, rune3nativeMagicDodgeX3=2000 with aura rollback. All incoming coefficients read aura snapshot, not current rune. Originalcost/CD retained. Full shield coexistence and GUI remain unverified.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
