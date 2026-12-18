"""Basic book entrances, actual learned strengthening passives and NightFX."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-secondary-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Rogue_Secondary')
    basic=tree.chain([*[node(0,60,(aid,0,0)) for aid in range(15380,15386)],node(0,69,(15380,0,(1,'X1'))),node(0,69,(15383,0,(1,'X1'))),node(0,268)])
    h,rs,e=read_table(setting/'spell.txt');changed=[]
    for r in rs:
        if len(r)<len(h):continue
        sid=r[h.index('SpellCommonAttribute.ID')];values={}
        if sid=='1540':values={'OnCast':basic,'LockType':0,'TargetObjectType':1,'TargetRelationship':1}
        elif sid=='1549':values={'OnCast':0,'AfterEffect':node(1,141,(1541,0,0)),'BeforeEffect':node(1,1,((4,'X4'),(2,'X2'),0)),'OnExCast1':101,'ExCastTime1':250,'LockType':1,'RangeType':0,'MaxTargetCount':1,'MaxGrids':5,'MaxDistance':640,'AttackType':4,'JudgeType':1,'IgnoreClientTarget':0,'NextSpell':0}
        elif sid=='1532':values={'OnCast':tree.chain([node(0,268,(1732,0,0)),int(r[h.index('SpellCommonAttribute.OnCast')])])}
        elif sid=='1544':values={'OnCast':tree.chain([node(0,69,(15440,0,5000)),node(0,69,(15441,0,5000))])}
        # Legacy1949 is not a free movement action from an uninscribed book.
        elif sid=='1949':values={'CanEquip':0}
        for k,v in values.items():r[h.index('SpellCommonAttribute.'+k)]=str(v)
        if values:changed.append((sid,r[h.index('SpellCommonAttribute.RuneSlotID')],values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'spell_var.txt')
    for r in rs:
        if len(r)>=len(h) and r[h.index('ID')]=='1540' and r[h.index('Level')].isdigit():
            assert 'X1' not in r
            i=next(i for i in range(1,13) if not r[h.index('Variable'+str(i))])
            r[h.index('Variable'+str(i))]='X1';r[h.index('Value'+str(i))]=str(9000+3000*int(r[h.index('Level')]))
    write_table(out/'spell_var.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid,duration in ((17320,1000),(17321,3000),(17330,10000),(17331,5000),(17332,1000),(15440,5000),(15441,5000)):
        assert str(sid) not in existing
        src=client[str(sid)];row={k:src.get(k,'0') or '0' for k in h}
        row.update(TemplateID=str(sid),Group=str(sid),Category='2' if 17330<=sid<=17332 else '1',Type='0',Duration=str(duration),Interval='0',Delay='0',OnAppendID=str(node(0,224)) if sid==17320 else str(node(0,1,(34,(2,'X2'),0))) if sid==17321 else '0',OnRemoveID='0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='3' if sid>=17330 else '1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changed,
      'basis':'Basic1540was empty: uninscribed9/12sColdguarantee for actually learned combo children only, preserves book acquisition/cost/CD and does not carry advanced rune states. Basic1549real object hit uses nativeX2coefficient+X4flat,5gridrange, reference4sdelay/6srunSlow; nativeX3negative percentage snapshots targetrunFrames then existing delay converts to ms. It never grants Recall. Main1532invokes actually learned1732passive before normal mark-gated stealth; guaranteed17320one second, nativeX1chance clears20440..43and17321three-second resistanceX2. Enhanced1733applies17330/31/32with native1/5/10s state durations;5s per-caster trigger cooldown. NativeX1 interpreted asRATE_MAXdamage bonus (rank3=3%), X2as percentage potion reduction(rank3=30%); units are explicit reconstruction because referenceC#has no1732/1733skill files. Current C#skilldata says passives automatically equip; no expanded slot schema or awakened-page unlock is introduced. Night1544uses actual15440/41five-secondFX, existingWSX1coeffs/cooldowns/timings remain. Rain1543existing damage graph retained for actual WS validation.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
