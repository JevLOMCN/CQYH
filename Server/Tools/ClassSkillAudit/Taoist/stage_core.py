"""Append-only, latest-runtime-based Taoist core candidate. Never deploys."""
from pathlib import Path
import argparse,hashlib,json,sys
BASE=Path(__file__).resolve().parent
sys.path.insert(0,str(BASE.parent))
from catalog import ROOT
from native_config import Modifiers,read_table,write_table
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--setting',type=Path,default=ROOT/'setting');parser.add_argument('--output',type=Path,default=BASE/'candidate-core');a=parser.parse_args()
    a.output.mkdir(exist_ok=True);tree=Modifiers(a.setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Taoist_Core')
    h,rs,e=read_table(a.setting/'spell.txt');p='SpellCommonAttribute.';changes=[]
    for r in rs:
        if len(r)<len(h):continue
        sid=r[h.index(p+'ID')];rune=r[h.index(p+'RuneSlotID')];v={}
        if sid=='3019':v={'CasterCheckNode':node(0,268,(3019,2,0)),'OnCast':node(0,268,(3019,0,0))}
        elif sid in ('3020','3021'):
            # Current WS geometry, cooldown and X1=.8/.9 are authoritative
            # native inputs; reference timing establishes one final damage.
            v={'OnExCast5' if sid=='3020' else 'OnExCast1':103,'HardTime':1750,'HardTimeAffectedByCharLevel':0,'BeforeEffect':node(1,1,(0,(1,'X1'),0))}
            if sid=='3021':v['ExCastTime1']=900
        elif sid=='3028':
            # Object lock is established by the actual request at normal
            # preparation, then child30280 uses its own moving damage bullet.
            v={'OnPrepare':17,'OnExCast1':1,'OnExCast2':node(0,205,(30280,0,0)),'NextSpell':30280}
        elif sid=='30280':
            v={'OnCast':node(0,5),'BeforeEffect':node(1,1,((1,'X1'),(2,'X2'),0))}
        if v:
            assert sid not in ('3019','3020','3021','3028','30280') or all(r[h.index(p+k)]=='0' for k in v if k.startswith('On')),('Already integrated, inspect latest baseline',sid,rune)
            for k,x in v.items():r[h.index(p+k)]=str(x)
            changes.append({'id':sid,'rune':rune,'fields':v})
    assert len(changes)==5,len(changes)
    write_table(a.output/'spell.txt',h,rs,e)
    h,rs,e=read_table(a.setting/'spell_var.txt')
    # Reference30280 level0/1 flat10/16 plus tao1.0/1.1. Existing orphan
    # native1..4/2..6/-5000 has no consuming handler; record replacement.
    replaced=[]
    for r in rs:
        if len(r)<len(h) or r[h.index('ID')]!='30280':continue
        level=int(r[h.index('Level')]);assert level in (0,1)
        replaced.append(dict(zip(h,r)))
        for j in range(1,13):r[h.index('Variable'+str(j))]='';r[h.index('Value'+str(j))]=''
        for k,v in {'Variable1':'X1','Value1':str((10,16)[level]),'Variable2':'X2','Value2':str((10000,11000)[level])}.items():r[h.index(k)]=v
    assert len(replaced)==2
    write_table(a.output/'spell_var.txt',h,rs,e);tree.write(a.output/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((a.setting/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','modifier_tree.mdf')},'changes':changes,'nodes':tree.added,'basis':'3019 uses native saved pet9291/type1, normal3008 lifetime/AI and global two-pet cap, no advanced rune inheritance.3028 actual30280child, object target, own projectile and reference10/16+1.0/1.1tao.3020 impact1500ms from currentWS fifth phase and3021 reference900ms, single currentWSgeometry scan each; life1750covers impact. NativeX1=.8/.9and300000msCD retained, not reference2.5/3.0or120/60sec. No client edits, no deployment. Missing swords trap visuals and other skills are separately pending.','gui_verified':False,'ws_verified':False}
    manifest['replaced_orphan_child_variables']=replaced
    (a.output/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(a.output)
if __name__=='__main__':main()
