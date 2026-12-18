"""Independent support candidate, optionally overlaying the first core candidate."""
from pathlib import Path
import argparse,csv,io,json,hashlib,sys
BASE=Path(__file__).resolve().parent
sys.path.insert(0,str(BASE.parent))
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,default=ROOT/'setting');p.add_argument('--output',type=Path,default=BASE/'candidate-shield');a=p.parse_args();a.output.mkdir(exist_ok=True)
    def src(n):return a.setting/n if (a.setting/n).is_file() else ROOT/'setting'/n
    tree=Modifiers(src('modifier_tree.mdf'));changes=[]
    h,rs,e=read_table(src('spell.txt'));pre='SpellCommonAttribute.'
    for r in rs:
        if len(r)<len(h) or r[h.index(pre+'ID')]!='3025':continue
        assert r[h.index(pre+'OnCast')]=='0'
        v={'CastType':1,'LockType':0,'TargetObjectType':1,'TargetRelationship':1,'OnCast':tree.node(0,268,(3025,0,0),'Taoist_Shield')}
        for k,x in v.items():r[h.index(pre+k)]=str(x)
        changes.append({'id':3025,'rune':r[h.index(pre+'RuneSlotID')],'fields':v})
    assert len(changes)==4
    write_table(a.output/'spell.txt',h,rs,e)
    keys=crypto.load_tables(Path(r'D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    h,rs,e=read_table(src('aura.txt'));existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    for rune in range(4):
        aid=str(30250+2*rune);assert aid not in existing
        d={k:client[aid].get(k,'0') or '0' for k in h}
        for k in h:
            if k.startswith(('On','Before','After')) and k.endswith('ID'):d[k]='0'
        d.update(TemplateID=aid,Group='3025',Category='0',Type='0',Interval='0',Delay='0',Duration='30000',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([d[k] for k in h])
    write_table(a.output/'aura.txt',h,rs,e);tree.write(a.output/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256(src(n).read_bytes()).hexdigest() for n in ['spell.txt','aura.txt','modifier_tree.mdf']},'nodes':tree.added,'changes':changes,'basis':'ActualWS3025type5hasMP/material-consuming timed shield, nativepassive0wrong. Active1normal34candidate; actual33switch path remains pending routing audit before acceptance. ActualWS30250/52/54/56visuals. PrivateperAuraeffectValue pool avoids sharedcatDmgAbsorb interactions. Reconstruction: nativeX1asfixedcapacity110..170/130..250, nativeX2*10msduration25..40s/40..70s; semantics inferred from nativevariation and WSrune description, not recovered coefficients. NativeX3asrune2outgoing6/9/12/15percent. Petdamagepenalty50/40/30/20percent per reference30251. No attribute/packet/saveABI changes. RootCD/MP/offhandcost unchanged. SharedIncominghook required. Not deployed/accepted.','gui_verified':False,'ws_verified':False,'needs_public_patch':'PUBLIC_SHIELD_INTEGRATION.patch'}
    (a.output/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(a.output)
if __name__=='__main__':main()
