"""Restore the two authored Protection states, retaining existing skill costs/CD."""
from pathlib import Path
import csv,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    source=BASE/'archer-evasion-candidate';out=BASE/'archer-protection-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    check=tree.node(1,7,(1,0,0),'Archer_PhysicalOnly')
    dodge=tree.node(1,45,(2,0,0),'Archer_ProtectionDodge')
    tree.link(check,yes=dodge);tree.link(dodge,parent=check)
    stab=tree.node(1,7,(4,0,0),'Archer_PhysicalStab')
    archery=tree.node(1,7,(5,0,0),'Archer_PhysicalArchery')
    tree.link(check,no=stab);tree.link(stab,yes=dodge,no=archery);tree.link(archery,yes=dodge)
    register=tree.node(0,14,(3,check,0),'Archer_ProtectionRegister')
    # Native modifiers accept milliseconds while the reference speed changes
    # are frame deltas. ceil(abs(delta)*1000/16) preserves -3/-5 exactly.
    speed=tree.chain([tree.node(0,1,(18,-188,0),'Archer_WalkAcceleration'),tree.node(0,1,(19,-313,0),'Archer_RunAcceleration')])
    wind_speed=tree.chain([tree.node(0,1,(18,-188,0),'Archer_WindWalk'),tree.node(0,1,(19,-313,0),'Archer_WindRun'),
        tree.node(0,1,(14,(3,'X3'),0),'Archer_WindMinAttack'),tree.node(0,1,(15,(3,'X3'),0),'Archer_WindMaxAttack')])
    roots={}
    for rune in range(4):
        roots[rune]=tree.chain([tree.node(0,69,(20490+rune*2,0,(1,'X1')),'Archer_DivineWindow'),
            tree.node(0,69,(20491+rune*2,0,(2,'X2')),'Archer_WindWindow')])
    sh,sr,se=read_table(source/'spell.txt');changes=[]
    for row in sr:
        if len(row)<len(sh) or row[sh.index('SpellCommonAttribute.ID')]!='2049':continue
        rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')]);col=sh.index('SpellCommonAttribute.OnCast')
        assert row[col]=='0';row[col]=str(roots[rune]);changes.append({'spell':2049,'rune':rune,'on_cast':roots[rune]})
    assert len(changes)==4
    baseline=ROOT/'setting/aura.txt'
    deployed=BASE/'archer-protection-candidate-deployment.json'
    if deployed.exists():baseline=Path(json.loads(deployed.read_text(encoding='utf-8-sig'))['backup'])/'aura.txt'
    ah,ar,ae=read_table(baseline);existing={row[ah.index('TemplateID')] for row in ar if len(row)>ah.index('TemplateID')}
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={row['TemplateID']:row for row in csv.DictReader(io.StringIO(text),delimiter='\t')}
    auras=[]
    for ident in range(20490,20498):
        assert str(ident) not in existing
        row={key:'0' for key in ah};row.update({k:v for k,v in client[str(ident)].items() if k in row and v!=''})
        row.update(TemplateID=str(ident),Group=str(ident),Category='1',TimeCover='1',StackResetTime='1',
            StackSameIdSameCaster='1',StackSameIdDiffCaster='1',InitStackCount='1',MaxStackCount='1',
            StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='1')
        row['OnAppendID']=str(register if ident%2==0 else wind_speed if ident==20493 else speed)
        ar.append([row[key] for key in ah]);auras.append({'id':ident,'on_append':int(row['OnAppendID'])})
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);tree.write(out/'modifier_tree.mdf')
    report={'staged_only':True,'spells':changes,'auras':auras,'new_nodes':tree.added,
        'evidence':'Actual WS aura20490..20497 names plus existing spell_var X1/X2. Protection X1 is the short dodge duration (rune2 extends it); Wind X2 is movement-state duration. Wind rune1 adds existing X3 to native archery/physical min/max.',
        'speed_source':'Reference buff20491/93/95/97: walk-3/run-5 frame deltas; normalized to native millisecond modifier contract; rollback is native aura lifecycle.',
        'preserved':'Original modifier nodes, all other spells, MP costs, cooldowns, existing rank/rune parameter values; no invincibility against magical attacks.'}
    (out/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'output':str(out),'spell_variants':len(changes),'auras':auras,'appended_nodes':len(tree.added)},ensure_ascii=True))
if __name__=='__main__':main()
