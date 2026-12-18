"""Orphan strengthened skill data; hooks remain in separate review patch."""
from pathlib import Path
import argparse,csv,io,hashlib,json,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,default=ROOT/'setting');p.add_argument('--output',type=Path,default=BASE/'candidate-strengthen');a=p.parse_args();a.output.mkdir(exist_ok=True)
    def src(n):return a.setting/n if (a.setting/n).is_file() else ROOT/'setting'/n
    tree=Modifiers(src('modifier_tree.mdf'))
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Taoist_Strengthen')
    h,rs,e=read_table(src('spell.txt'));pre='SpellCommonAttribute.';changes=[]
    for r in rs:
        if len(r)<len(h) or r[h.index(pre+'ID')]!='31040':continue
        assert r[h.index(pre+'OnCast')]=='0'
        v={'OnCast':103,'BeforeEffect':node(1,1,((1,'X1'),(2,'X2'),0)),'LockType':3,'MaxDistance':2560,'MaxGrids':20,'HardTime':0}
        for k,x in v.items():r[h.index(pre+k)]=str(x)
        changes.append({'id':31040,'fields':v})
    assert len(changes)==1;write_table(a.output/'spell.txt',h,rs,e)
    keys=crypto.load_tables(Path(r'D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    h,rs,e=read_table(src('aura.txt'));existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    chain=[]
    # Direct rollback-compatible nodes, never inside condition branches.
    for attr in (10,11):chain.append(node(0,2,(attr,(1,'X1'),0)))
    for attr in (2,3,4,5):chain.append(node(0,1,(attr,(2,'X2'),0)))
    for attr in (6,7,10,11):chain.append(node(0,1,(attr,(3,'X3'),0)))
    chain.append(node(0,1,(16,(4,'X4'),0)));append=tree.chain(chain)
    for aid in ('31010','31011','31040'):
        assert aid not in existing
        d={k:client[aid].get(k,'0') or '0' for k in h}
        for k in h:
            if k.startswith(('On','Before','After')) and k.endswith('ID'):d[k]='0'
        d.update(TemplateID=aid,Group=aid,Duration='20000' if aid!='31011' else '60000',Interval='0',Delay='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1' if aid=='31010' else '0',OnAppendID=str(append) if aid=='31010' else '0',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([d[k] for k in h])
    write_table(a.output/'aura.txt',h,rs,e);tree.write(a.output/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256(src(n).read_bytes()).hexdigest() for n in ['spell.txt','aura.txt','modifier_tree.mdf']},'changes':changes,'nodes':tree.added,'basis':'ActualWS31010soulresonance20s/31011cooldown60s.3101normalacceptedrootcastsonly(no3000slashorchildren), one naturalX1chance roll, preserved nativeevent60sCD. Reconstruction interpretationX2selfTao-percent,X3selfphysical/magicdef-flat,X4petphysical/Taoatk-flat,sidecarX5petHP-flat. SeparateperAura4-slot snapshots, direct rollback nodes.3104captures same-owner livegreen/redpoison before actualHPdebit/deathcleanup, only actualnaturaldeath consumes eventX1=20sCD. Normal31040childusesownnativeX1flat15..+X2coef.5andcurrent5-gridrectangle/six-targetgeometry; noGMkillcounts, nochildrecursion. Remainingpoison-dependent scaling is not recovered or implemented; this base explosion is not full balance acceptance. No common/ABI/client changes here; sourcehooksrequirePUBLIC_STRENGTHEN_INTEGRATION.patch.','gui_verified':False,'ws_verified':False}
    (a.output/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(a.output)
if __name__=='__main__':main()
