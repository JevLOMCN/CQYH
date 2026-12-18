"""Client-authored Dragon Steed states, real speed and exit buffs."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'spear-steed-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Spear_Steed')
    h,rs,e=read_table(setting/'spell.txt')
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.ID')]!='1212':continue
        for k,v in {'OnCast':node(0,268,(1212,0,0)),'LockType':0,'TargetObjectType':1,'TargetRelationship':1}.items():row[h.index('SpellCommonAttribute.'+k)]=str(v)
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    for sid in (12120,12121,12122,12123,12124,12126,12127,12128):
        assert str(sid) not in existing
        src=client[str(sid)];row={k:src.get(k,'0') or '0' for k in h}
        mounted=sid<=12122
        if mounted:append=tree.chain([node(0,1,(18,-188,0)),node(0,1,(19,-188,0))])
        elif sid in (12126,12127,12128):append=tree.chain([node(0,1,(18,-125,0)),node(0,1,(19,-125,0))])
        elif sid==12123:append=tree.chain([node(0,1,(18,-188,0)),node(0,1,(19,-313,0)),node(0,1,(7,(2,'X2'),0))])
        else:append=node(0,1,(34,(2,'X2'),0))
        row.update(TemplateID=str(sid),Group=str(sid),Category='1',Type='0',Duration='5000' if sid in (12123,12124) else '10000',Interval='0',Delay='0',OnAppendID=str(append),OnRemoveID=str(node(0,268,(12126,0,0))) if mounted else '0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,
      'basis':'Reference Dragon Steed is rider aura12120/21/22, clientCQ_Skill_Spear_1.*Horse*, not an independently attacking horse NPC. Native10s duration, reference mount3frames speed; successful active/switch cast removes rider aura, natural expiry also follows actual Lua exit buffs. Follow12126/27/28 ten seconds2frames; rune1additional12123five seconds3walk/5run frames and nativeX2=25maxAttack; rune2five seconds12124nativeX2=-1400 becomes14percentresistance. Speeds follow authoritativeC#frames because nativeX3 -800/-2000 units are not directly compatible with native milliseconds. Early actualexitremaining>5s reduces1212CD bynativeX4=5s. Actual specified player25340/20472/73/74 immunity in bullet andDoT, not blanket invincibility. No mount inventory acquired, no forged autonomous summon; visual GUI remains unverified. Optional DragonGuard1126not granted.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
