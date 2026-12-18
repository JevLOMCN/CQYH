"""Bind verified behind-only extra damage to actual15311 afterimage aura."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-backstab-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0):
        n=tree.node(kind,key,params,'Rogue_Backstab');tree.link(n,yes=yes);return n
    effect=tree.chain([node(1,8,(0,(3,'X3'),0)),node(1,6,(15311,1,1500))])
    behind=node(1,23,(2,0,0),yes=effect)
    check=node(1,36,(1930,65535,0),yes=behind)
    equip=tree.chain([node(0,17,(10,node(1,141),0)),node(0,17,(8,check,0))])
    h,rs,e=read_table(setting/'spell.txt')
    for r in rs:
        if len(r)>=len(h) and r[h.index('SpellCommonAttribute.ID')]=='1531' and r[h.index('SpellCommonAttribute.RuneSlotID')]=='2':r[h.index('SpellCommonAttribute.OnEquip')]=str(equip)
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');assert not any(len(r)>=len(h) and r[h.index('TemplateID')]=='15311' for r in rs)
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    t,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    src=next(r for r in csv.DictReader(io.StringIO(t),delimiter='\t') if r.get('TemplateID')=='15311')
    row={k:src.get(k,'0') or '0' for k in h}
    row.update(TemplateID='15311',Group='15311',Category='1',Type='0',Duration='1500',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',OnAppendID='0',OnRemoveID='0',OnTimeupID='0',Interval='0')
    rs.append([row[k] for k in h]);write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    names=('spell.txt','aura.txt','modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in names},'nodes':tree.added,
        'basis':'Native Bullet23 mode2 verifies target faces away from caster. Actual Critical1930 with learned parent1531rune2 adds parentX3flat afterdefense and applies reference15311afterimage1500ms to its own caster. Front attacks neither gain this extra nor create the cue; exact current learned inscription selected by parentSwitchSpell.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
