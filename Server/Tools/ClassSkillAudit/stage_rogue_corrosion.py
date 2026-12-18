"""Corrosive cloud marks actual NPC occupants; original caster ignores armor."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-corrosion-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Rogue_Corrosion')
    scan=tree.chain([node(0,70,(1,0,0)),node(0,10,(15425,0,2500))])
    h,rs,e=read_table(setting/'spell.txt');found=0
    for r in rs:
        if len(r)>=len(h) and r[h.index('SpellCommonAttribute.ID')]=='15422':
            r[h.index('SpellCommonAttribute.IgnoreDefense')]='1'
        if len(r)>=len(h) and r[h.index('SpellCommonAttribute.ID')]=='15425':
            values={'OnCast':scan,'BeforeEffect':0,'AfterEffect':0,'OnExCast1':0,'LockType':3,'RangeType':7,'RangeParam1':5,'MaxTargetCount':25,'TargetObjectType':2,'TargetRelationship':4,'TrigEvent':0,'InitialCostValue':0,'InitialCostValuePct':0,'SelfCoolDown':0,'GroupCoolDown':'','CasterCCLimitBits':0}
            for k,v in values.items():r[h.index('SpellCommonAttribute.'+k)]=str(v)
            found+=1
    assert found==1;write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'missile.txt');found=0
    for r in rs:
        if len(r)>=len(h) and r[h.index('ID')]=='15422':
            tick=tree.chain([node(2,1,(sid,0,0)) for sid in (15420,15421,15425)])
            for k in ('OnCreateID','OnTimeupID'):r[h.index(k)]=str(tick)
            found+=1
    assert found==1;write_table(out/'missile.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');assert not any(len(r)>=len(h) and r[h.index('TemplateID')]=='15425' for r in rs)
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    src=next(r for r in csv.DictReader(io.StringIO(text),delimiter='\t') if r.get('TemplateID')=='15425')
    row={k:src.get(k,'0') or '0' for k in h}
    row.update(TemplateID='15425',Group='15425',Category='2',Type='0',Duration='2500',Interval='0',Delay='0',OnAppendID='0',OnRemoveID='0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='3',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
    rs.append([row[k] for k in h]);write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','missile.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,
      'basis':'Actual15422corrosive cloud2s pulses preserve owner/allied dodge and add real15425NPCoccupant marker. Before damage, only the actual caster with learned1542rune2 and its own15425 on NPC ignores defense on that private bullet. Never affects players or grants another attacker armor bypass. 2500msmarker spans real2s native field pulse; C#1500ms differs explicitly. Expiry/moving out stops refresh and bypass expires naturally. Suffocation15422hiddenHP-loss child bypasses armor so highDefense cannot cancel the configured periodicHP loss.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
