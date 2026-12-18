"""Actual Calamity arrival damage and nonstacking moving FirePath fields."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-blink-extras-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Rogue_BlinkExtras')
    h,rs,e=read_table(setting/'spell.txt')
    for r in rs:
        if len(r)<len(h):continue
        sid=r[h.index('SpellCommonAttribute.ID')];values={}
        if sid=='15370':values={'OnCast':103,'BeforeEffect':node(1,1,(0,(1,'X1'),0)),'AfterEffect':0,'LockType':4,'RangeType':7,'RangeParam1':3,'MaxTargetCount':8,'AttackType':4,'JudgeType':1,'CasterCCLimitBits':0,'InitialCostValue':0,'SelfCoolDown':0,'GroupCoolDown':''}
        elif sid=='15371':values={'OnCast':103,'BeforeEffect':node(1,1,((3,'X3'),0,0)),'AfterEffect':0,'LockType':3,'RangeType':11,'RangeParam1':1,'IgnoreDefense':1,'AttackType':4,'JudgeType':1,'MaxTargetCount':8,'CasterCCLimitBits':0}
        elif sid=='15372':values={'OnCast':node(0,7,(15370,0,0)),'BeforeEffect':0,'AfterEffect':0,'LockType':4,'RangeType':11,'InitialCostValue':0,'SelfCoolDown':0,'GroupCoolDown':'','CasterCCLimitBits':0}
        for k,v in values.items():r[h.index('SpellCommonAttribute.'+k)]=str(v)
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'missile.txt');found=0
    for r in rs:
        if len(r)>=len(h) and r[h.index('ID')]=='15370':
            for k,v in {'OnCreateID':0,'OnTimeupID':node(2,1,(15371,0,0)),'OnCollisionID':0,'Delay':1000,'Interval':1000,'LifeTime':6000}.items():r[h.index(k)]=str(v)
            found+=1
    assert found==1;write_table(out/'missile.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');assert not any(len(r)>=len(h) and r[h.index('TemplateID')]=='15371' for r in rs)
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    src=next(r for r in csv.DictReader(io.StringIO(text),delimiter='\t') if r.get('TemplateID')=='15371')
    row={k:src.get(k,'0') or '0' for k in h}
    row.update(TemplateID='15371',Group='15371',Category='1',Type='0',Duration='6000',Interval='250',Delay='250',OnAppendID='0',OnRemoveID='0',OnTimeupID=str(node(0,268,(1537,1,0))),RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
    rs.append([row[k] for k in h]);write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','missile.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,
      'basis':'Only successful Blink arrival invokes the learned rune effect. Calamity15370nativeX1coefficient and actual3x3arrival damage. FirePath15371owner state uses actualWSX1=6000ms;250mschecks only while moving, real15370field6s/currentgrid, duplicate sameowner+scene+grid forbidden for field lifetime. Native15371field damage uses actualWSX3flat5/6/7/8 and defense bypass; referenceC#flat3/6/9/12 differs explicitly. Logout forgets tile tracking. Calamity post-kill refresh window remains for subsequent stage, not claimed complete.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
