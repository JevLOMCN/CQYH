"""Actual active Ward/Bell roots, original client states and reflection."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table

def main():
    setting=ROOT/'setting';out=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\warrior-defense-candidate');out.mkdir(exist_ok=True)
    tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Warrior_Defense')
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for r in rs:
        if len(r)<len(h):continue
        sid=r[h.index('SpellCommonAttribute.ID')];values={}
        if sid in ('1046','1047'):
            assert r[h.index('SpellCommonAttribute.CastType')]=='0'
            values={'CastType':1,'LockType':0,'TargetObjectType':1,'TargetRelationship':1,'OnCast':0,'ExCastTime1':250,'OnExCast1':node(0,268,(int(sid),0,0)),'HardTimeAffectedByCharLevel':0}
        elif sid in ('10470','10471','10472','10473'):
            flat=(3,'X3') if sid=='10473' else (1,'X1')
            values={'OnCast':103,'BeforeEffect':node(1,1,(flat,(2,'X2'),0)),'LockType':1,'RangeType':0,'MaxTargetCount':1,'TargetObjectType':1,'TargetRelationship':4,'MaxGrids':20,'MaxDistance':2560,'TrigEvent':0,'CastType':2,'CanEquip':0,'JudgeType':0,'HardTime':0}
        for k,v in values.items():r[h.index('SpellCommonAttribute.'+k)]=str(v)
        if values:changes.append((sid,r[h.index('SpellCommonAttribute.RuneSlotID')],values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    for sid in (10460,10461,10462,10470,10471,10472,10473):
        assert str(sid) not in existing;src=client[str(sid)];r={k:src.get(k,'0') or '0' for k in h}
        ward=sid<10470;append=0
        if ward:
            nodes=[node(0,1,(a,(1,'X1'),0)) for a in (4,5)]
            if sid==10461:nodes += [node(0,1,(a,(2,'X2'),0)) for a in (2,3)]
            append=tree.chain(nodes)
        r.update(TemplateID=str(sid),Group=str(sid),Category='1',Type='0',Duration=src['Duration'],Interval='0',Delay='0',OnAppendID=str(append),OnRemoveID='0' if ward else str(node(0,268,(1047,1,0))),TrigOnRemoveWhenTimeup='1' if not ward else '0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1' if ward else '6' if sid==10471 else '4',MaxStackCount='1' if ward else '6' if sid==10471 else '4',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([r[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    (out/'manifest.json').write_text(json.dumps({'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changes,'basis':'1046/1047are timed MP-consuming defensive casts per WSdescription and C#actualB01/A01, wrongly nativepassive/no effect. Actual WSclient has type5on these7variants; native5isTotal, correctly map nativeactive1and leave client5unchanged.250ms effect; preserve original20s/120s self+group5/6 cooldowns rather than C#15s/60s. Ward actual WS10460/61/62resources5/5/10s, nativeX1magicdeflower/upper, thicknessX2physicaldef, X4explicitly interpreted3/5percent magic mitigation, reject new hostile player slow by actual positive walk/run interval A/B nodes (does not blanket-block controls/NPC/self). Bell actual4/6/4/4souls and10/15/10/10s, nativeX1physicalblock, X3explicitly interpreted extra player-leech suppression. Real10470..73reflection children onlyagainstplayer, nativeflatX1+coefX2/rune3flatX3+coefX2; no events/reflect recursion. Naturalunusedsouls refund5s each per reference to actual self and authoredgroups, no death/dispel/used-soul refunds. Privateperbulletleech snapshot cleansInit/UnInit and preserves final-soul suppression without changing persisted/packet ABI. GUI not claimed. Pending real acceptance.'},indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
