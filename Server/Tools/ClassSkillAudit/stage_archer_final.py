"""Finish target masks, all physical guard types and Clear Mind soul chance."""
from pathlib import Path
import hashlib,json,struct
from native_config import Modifiers,read_table,write_table
from catalog import ROOT
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    out=BASE/'archer-final-candidate';out.mkdir(exist_ok=True);tree=Modifiers(ROOT/'setting/modifier_tree.mdf');patched=[]
    original_count=tree.count
    def node(kind,key,params=(0,0,0),yes=0,next=0):
        n=tree.node(kind,key,params,'Archer_Final');tree.link(n,yes=yes,next=next);return n
    def record(i):return struct.unpack_from('<6i',tree.blob,12+i*3236)
    def label(i):return tree.blob[12+i*3236+24:12+i*3236+152].split(b'\0')[0]
    for i in range(original_count):
        kind,parent,yes,no,nxt,key=record(i)
        if label(i).startswith(b'Archer_PhysicalOnly_'):
            assert kind==1 and key==7 and no==0
            archery=node(1,7,(5,0,0),yes=yes);stab=node(1,7,(4,0,0),yes=yes)
            tree.link(stab,no=archery);struct.pack_into('<i',tree.blob,12+i*3236+12,stab);patched.append({'id':i,'change':'guard covers nativephysical1/stab4/archery5'})
        if kind==1 and key==48 and nxt and label(nxt).startswith(b'Archer_ResetIdleRegen_'):
            assert record(no)[0]==1 and record(no)[5]==139
            advance=int(tree.blob[12+no*3236+156:12+no*3236+1180].split(b'\0')[0])
            gain=node(1,139,(advance,0,0));roll=node(1,2,(2500,0,0),yes=gain)
            basic=node(1,36,(2041,4,0),yes=roll,next=nxt)
            struct.pack_into('<i',tree.blob,12+i*3236+16,basic);patched.append({'id':i,'change':'ClearMind25% additional soul on actual BasicShooting rune2 hit'})
    assert len(patched)==5,patched
    # These are five explicitly listed edits to this round's authored nodes;
    # every legacy node and other byte in the original prefix stays untouched.
    allowed={12+x['id']*3236+(12 if 'guard' in x['change'] else 16)+j for x in patched for j in range(4)}
    assert all(a==b or i in allowed for i,(a,b) in enumerate(zip(tree.original,tree.blob[:len(tree.original)])))
    tree.original=bytes(tree.blob[:len(tree.original)])
    sh,sr,se=read_table(ROOT/'setting/spell.txt');children={str(i) for i in (20571,20572,20538,20539,20540,20541,20543,20532,20533)}
    for row in sr:
        if len(row)>=len(sh) and row[sh.index('SpellCommonAttribute.ID')] in children:row[sh.index('SpellCommonAttribute.TargetObjectType')]='3'
    write_table(out/'spell.txt',sh,sr,se);tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','aura.txt'):(out/name).write_bytes((ROOT/'setting'/name).read_bytes())
    (out/'manifest.json').write_text(json.dumps({'nodes':tree.added,'authored_node_edits':patched,
      'basis':'Rapid children accept roles and NPCs just like the parent, retaining native hostility checks. Divine Grace covers all three native physical attack types, leaving magic/tao attacks unchanged. Normal root rank duration/CD values remain untouched.',
      'reconstructed_balance':'Clear Mind description advertises a chance but has no probability variable;25% is an explicitly reconstructed configurable MDF chance, not recovered official balance. Extra souls advance the current Focus rune phase and do not immediately add another bonus damage shot.',
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')}},ensure_ascii=False,indent=2),encoding='utf-8');print(str(out))
if __name__=='__main__':main()
