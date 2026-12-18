"""Restore Sacrifice damage/healing and bounded on-hit duration extension."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
STATES=(15450,15452,15454,15457)

def main():
    out=BASE/'rogue-sacrifice-candidate';out.mkdir(exist_ok=True)
    setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Rogue_Sacrifice');tree.link(n,yes=yes,no=no);return n
    roots={};append={}
    for rune,aid in enumerate(STATES):
        enhance=node(0,14,(8,node(1,8,((1,'X1'),0,0)),0))
        heal=node(1,22,(1,4095,0),yes=node(1,139,(node(0,35,((2,'X2'),(4,'X4'),0)),0,0)))
        if rune==2:
            heal=tree.chain([heal,node(1,139,(node(0,253,(aid,-5000,-1000)),0,0))])
        append[aid]=tree.chain([enhance,node(0,14,(10,heal,0))])
        roots[rune]=tree.chain([*[node(0,60,(other,0,0)) for other in STATES],node(0,69,(aid,0,7000 if rune==3 else 5000))])
    sh,sr,se=read_table(setting/'spell.txt')
    for row in sr:
        if len(row)>=len(sh) and row[sh.index('SpellCommonAttribute.ID')]=='1545':
            row[sh.index('SpellCommonAttribute.OnCast')]=str(roots[int(row[sh.index('SpellCommonAttribute.RuneSlotID')])])
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    slow=tree.chain([node(0,1,(18,188,0)),node(0,1,(19,188,0))])
    for row in ar:
        if len(row)>=len(ah) and row[ah.index('TemplateID')]=='15426':row[ah.index('OnAppendID')]=str(slow)
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in STATES:
        assert str(sid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group='1545',Category='1',Type='0',TimeCover='0',Duration='7000' if sid==15457 else '5000',
            StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',Interval='0',OnAppendID=str(append[sid]),OnRemoveID='0',OnTimeupID='0')
        ar.append([row[k] for k in ah])
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','missile.txt'):shutil.copy2(setting/name,out/name)
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')},'nodes':tree.added,
        'basis':'Native1545X1 outgoing damage percentage, X2 flat heal andX4 maxHP healing rate; only successful attack events targeting real players heal the owner. Reference5000ms ordinary/7000ms prolonged states. Bone rune adds1000ms per hit capped at5000ms remaining using Char253 negative type opt-in; does not replace an aura or re-register its executing callback. All original Char253 nodes use nonnegative type (full live MDF inspected), preserving their legacy behavior.',
        'interpretation':'X4 is applied as native maxHP rate together withX2 flat healing; reference short healing buffs have a different parameter layout. Preserve native values and document this parameter interpretation rather than claim exact official recovery.',
        'smoke_correction':'15426 movement modifiers now use188ms to produce the reference+3native frames; direct3 was truncated to zero by CONVERT_SPEED. New nodes appended, original MDF nodes preserved.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
