"""Restore rank-scaled Kick and explicit reference monster family predicates."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
from stage_monster_families import stage
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-kick-candidate';out.mkdir(exist_ok=True)
    families=stage(out);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Rogue_Kick');tree.link(n,yes=yes,no=no);return n
    damage=node(1,1,((1,'X1'),0,0))
    special=tree.chain([node(1,1,((1,'X1'),0,0)),node(1,143,((1<<5)|(1<<6),1,0),yes=node(1,1,((2,'X2'),10000,0)))])
    push=node(1,3,((4,'X4'),3,1))
    walk=node(1,4,(15331,0,(3,'X3')));stone=node(1,4,(49160,0,(3,'X3')))
    ordinary=node(1,102,(6,0,0),no=stone)
    eligible=node(1,22,(2,4095,0),yes=ordinary,no=walk)
    chance=node(1,2,((2,'X2'),0,0),yes=eligible)
    status=tree.chain([node(1,3,((4,'X4'),3,1)),chance])
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h):continue
        sid=row[h.index('SpellCommonAttribute.ID')];rune=row[h.index('SpellCommonAttribute.RuneSlotID')]
        if sid=='1536':values={'BeforeEffect':str(special if rune=='2' else damage),'AfterEffect':str(status if rune=='3' else push),'IgnoreDefense':'1' if rune=='2' else '0'}
        elif sid=='15336':values={'IgnoreDefense':'1'}
        else:continue
        for key,value in values.items():row[h.index('SpellCommonAttribute.'+key)]=value
        changes.append((sid,rune,values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'spell_var.txt')
    for row in rs:
        if len(row)<len(h) or row[h.index('ID')]!='1536' or not row[h.index('Level')].isdigit():continue
        assert 'X4' not in row
        i=next(i for i in range(1,13) if not row[h.index('Variable'+str(i))])
        row[h.index('Variable'+str(i))]='X4';row[h.index('Value'+str(i))]=str(1+int(row[h.index('Level')]))
    write_table(out/'spell_var.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');assert not any(len(r)>=len(h) and r[h.index('TemplateID')]=='49160' for r in rs)
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client=next(r for r in csv.DictReader(io.StringIO(text),delimiter='\t') if r['TemplateID']=='49160')
    row={k:'0' for k in h};row.update({k:v for k,v in client.items() if k in row and v!=''})
    row.update(TemplateID='49160',Group='49160',Category='2',Type='0',Duration='3000',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',OnAppendID=str(node(0,11)),OnRemoveID='0',OnTimeupID='0',Interval='0')
    rs.append([row[k] for k in h]);write_table(out/'aura.txt',h,rs,e)
    tree.write(out/'modifier_tree.mdf')
    for name in ('missile.txt','npc.txt'):shutil.copy2(setting/name,out/name)
    names=('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt','npc.txt','class_skill_monsters.txt')
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() if (setting/name).exists() else '__MISSING__' for name in names},'changes':changes,'nodes':tree.added,'monster_families':families,
        'basis':'Reference Kick pushes1/2/3/4grids at3frames/grid. Actual WS X1 flat damage retained (dragon runeX2 additional against exact Zuma/DemonDragon families). Legacy0.8weapon coefficient and pre-damage fixed400cm push removed. Rune3 uses actual WS X2 chance/X3duration, player walk-only and nonelite NPC petrification49160. Native quality>=6 excluded. Precision rune3 kill heal uses exact insect/pig family and nativeX2, no player/summon healing. StarBurst actual IgnoreDefense column fixed; IgnoreDefRate is not consumed by damage engine.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
