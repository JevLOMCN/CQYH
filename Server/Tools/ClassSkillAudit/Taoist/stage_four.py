"""Two-path FourSymbols candidate from current runtime, never deploys."""
from pathlib import Path
import argparse,csv,io,json,hashlib,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import crypto
from native_config import Modifiers,read_table,write_table

def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(exist_ok=True)
    tree=Modifiers(a.setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Taoist_Four')
    damage=node(1,1,((1,'X1'),(2,'X2'),0))
    h,rs,e=read_table(a.setting/'spell.txt');pre='SpellCommonAttribute.';changes=[]
    for r in rs:
        if len(r)<len(h) or r[h.index(pre+'ID')]!='3027':continue
        assert r[h.index(pre+'OnExCast1')]=='0' and r[h.index(pre+'ExCastTime1')]=='500'
        v={'OnExCast1':node(0,268,(3027,0,0)),'BeforeEffect':damage,'AttackType':3}
        for k,value in v.items():r[h.index(pre+k)]=str(value)
        changes.append({'id':3027,'rune':r[h.index(pre+'RuneSlotID')],'fields':v})
    assert len(changes)==4;write_table(a.output/'spell.txt',h,rs,e)
    keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    h,rs,e=read_table(a.setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    attack=[node(0,2,(attr,(1,'X1'),0)) for attr in (6,7,10,11)]
    defense=[node(0,2,(attr,(2,'X2'),0)) for attr in (2,3,4,5)]
    boost=tree.chain(attack+defense);holy=0 # WS maximum Holy damage uses AddHolyDamage, not undead-only32.
    for ident,duration,append,group in [('30270',3100,0,'3027'),('30276',5100,0,'3027'),('30273',20000,boost,'30273'),('30274',10100,holy,'30274')]:
        assert ident not in existing and ident in client
        d={k:client[ident].get(k,'0') or '0' for k in h}
        for k in h:
            if k.startswith(('On','Before','After')) and k.endswith('ID'):d[k]='0'
        d.update(TemplateID=ident,Group=group,Type='0',Category='0',Duration=str(duration),Interval='0',Delay='0',SaveToDB='0',RemoveWhenDead='1',CanDispel='1',OnAppendID=str(append),InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([d[k] for k in h])
    write_table(a.output/'aura.txt',h,rs,e);tree.write(a.output/'modifier_tree.mdf')
    m={'input_hashes':{n:hashlib.sha256((a.setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'changes':changes,'nodes':tree.added,'ws_verified':False,'gui_verified':False,'basis':'ActualWS enemy damage plus allied shield, player priority. Separate native scans preserve authored range/point/count and original500ms extra timing; normal root cost/CD unchanged. Reference30270 duration3100+1000rank for allies; rune1 self30276 duration5100+800rank even outside area, nativeX6 capacity instead of ordinary nativeX1. Reference30270/30276 reduce incoming30percent before independent fixed-capacity pool. Pet30273 20s attack/defense percentages from nativeX3/X4; rune3 nativeX6 interpreted as flatcatHolyDmg32 during WS30274 duration10100. Reconstructed damage nativeX2 flat plus Tao*nativeX5percent; olderC# flat25+1.0Tao differs, no official-coefficient claim. Reference shield80+50rank+Tao coefficient replaced by explicit existing nativeX1 capacity, not balance equivalence. X5/X6 use existing sidecar, never extraABI slots. No shared global absorb reset. Requires realWS enemy/friend/resource/expiry and rune tests.'}
    m['basis']=m['basis'].replace('rune3 nativeX6 interpreted as flatcatHolyDmg32 during WS30274 duration10100.','rune3 nativeX6 interpreted as WS maximum Holy damage during WS30274 duration10100: natural0..maximum at the existing spear post-defense hook, AoEquarter scaling; nativeundead-only32 stays unchanged.')
    (a.output/'manifest.json').write_text(json.dumps(m,indent=2),encoding='utf-8');print(a.output)
if __name__=='__main__':main()
