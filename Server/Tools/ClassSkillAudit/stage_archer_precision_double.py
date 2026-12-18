"""Restore the two missing native passive slots and their rune graphs."""
from pathlib import Path
import csv,io,json,hashlib
from native_config import Modifiers,read_table,write_table
from catalog import ROOT,crypto
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    out=BASE/'archer-precision-double-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(ROOT/'setting/modifier_tree.mdf')
    def branch(kind,key,params,yes=0,no=0,name='Archer_PassiveCheck'):
        n=tree.node(kind,key,params,name);tree.link(n,yes=yes,no=no);return n
    learn={}
    for sid,slot in ((2042,2),(2043,3)):
        equip=tree.node(0,192,(slot,0,0),'Archer_AutoEquipPassive')
        learn[sid]=branch(0,142,(slot,sid,0),no=equip)
    accuracy=tree.node(0,1,(20,(1,'X1'),0),'Archer_PrecisionAccuracy')
    # Broken armor proc: existingX2 is chance; newX3 is sourced rank defense.
    armor=tree.node(1,4,(20423,0,5000),'Archer_BrokenArmor')
    armor_roll=branch(1,2,((2,'X2'),0,0),yes=armor)
    armor_register=tree.node(0,17,(4,armor_roll,0),'Archer_ArmorProcRegister')
    dodge_stack=tree.node(1,6,(20421,0,5000),'Archer_DodgeCharge')
    dodge=branch(1,15,(2,0,0),yes=dodge_stack)
    dodge_register=tree.node(0,17,(2,dodge,0),'Archer_DodgeRegister')
    bonus=tree.node(1,1,((3,'X3'),10000,0),'Archer_LocustBonus')
    roll=branch(1,2,((2,'X2'),0,0),yes=bonus)
    basic=branch(1,36,(2041,65535,0),yes=roll)
    bonus_register=tree.node(0,17,(4,basic,0),'Archer_LocustRegister')
    # Each rune needs its own chain nodes; do not share mutable next links.
    precision={0:accuracy}
    for rune,register in ((1,armor_register),(2,dodge_register),(3,bonus_register)):
        precision[rune]=tree.chain([tree.node(0,1,(20,(1,'X1'),0),'Archer_PrecisionAccuracy'),register])
    extra=tree.node(1,12,((2,'X2'),0,0),'Archer_ExtraArrow')
    extra_roll=branch(1,2,((1,'X1'),0,0),yes=extra)
    extra_check=branch(1,36,(2041,65535,0),yes=extra_roll)
    double=tree.node(0,17,(2,extra_check,0),'Archer_DoubleArrowRegister')
    # Actual WS child parameters encode flat bonusX3 and attack multiplierX1.
    child_damage=tree.node(1,1,((3,'X3'),(1,'X1'),0),'Archer_ExtraArrowDamage')
    slow=tree.node(1,4,(20434,0,(2,'X2')),'Archer_IcePlayerSlow')
    freeze=tree.node(1,4,(20435,0,(2,'X2')),'Archer_IceMonsterFreeze')
    boss=branch(1,44,(0,0,0),no=freeze)
    monster=branch(1,22,(2,4095,0),yes=boss)
    ice=branch(1,22,(1,4095,0),yes=slow,no=monster)
    drain=tree.node(1,33,((2,'X2'),0,0),'Archer_ExorcismManaDrain')
    damage_bonus=tree.node(1,1,(0,(2,'X2'),0),'Archer_PunishmentMonsterBonus')
    normal=branch(1,44,(0,0,0),no=damage_bonus)
    normal_monster=branch(1,22,(2,4095,0),yes=normal)
    punished=tree.chain([tree.node(1,1,((3,'X3'),(1,'X1'),0),'Archer_PunishmentBase'),normal_monster])
    boost=tree.node(0,69,(20422,0,(2,'X2')),'Archer_DodgeAccuracyWindow')
    clear=tree.node(0,60,(20421,0,0),'Archer_ConsumeDodgeCharges')
    tree.link(boost,next=clear)
    stack_check=branch(0,67,(20421,20421,2),yes=boost)
    aura_graphs={20421:(0,stack_check),20422:(tree.node(0,1,(20,(3,'X3'),0),'Archer_DodgeAccuracyBoost'),0),
      20423:(tree.node(0,1,(3,(3,'X3'),0),'Archer_MaxDefenseReduction'),0),
      20434:(tree.node(0,71,name='Archer_IceWalkOnly'),0),20435:(tree.node(0,84,name='Archer_IceFreeze'),0)}
    sh,sr,se=read_table(ROOT/'setting/spell.txt')
    for row in sr:
        if len(row)<len(sh):continue
        ident=row[sh.index('SpellCommonAttribute.ID')];rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')]) if row[sh.index('SpellCommonAttribute.RuneSlotID')].isdigit() else -1
        if ident=='2042':values={'OnLearn':str(learn[2042]),'OnEquip':str(precision[rune])}
        elif ident=='2043':values={'OnLearn':str(learn[2043]),'OnEquip':str(double)}
        elif ident in ('20430','20431','20432','20433'):
            values={'BeforeEffect':str(punished if ident=='20433' else child_damage),'AfterEffect':str(ice if ident=='20431' else drain if ident=='20432' else 0)}
        else:continue
        for key,val in values.items():row[sh.index('SpellCommonAttribute.'+key)]=val
    vh,vr,ve=read_table(ROOT/'setting/spell_var.txt');vars_added=[]
    for row in vr:
        if len(row)<len(vh) or row[vh.index('ID')]!='2042':continue
        rune=int(row[vh.index('RuneSlotID')]);rank=int(row[vh.index('Level')])
        if rune not in (1,2):continue
        assert 'X3' not in row
        index=next(i for i in range(1,13) if not row[vh.index('Variable'+str(i))])
        value=([-3,-5,-7,-10] if rune==1 else [4,6,8,10])[rank]
        row[vh.index('Variable'+str(index))]='X3';row[vh.index('Value'+str(index))]=str(value)
        vars_added.append({'rune':rune,'rank':rank,'X3':value})
    ah,ar,ae=read_table(ROOT/'setting/aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>ah.index('TemplateID')}
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for ident,(on_append,after_stack) in aura_graphs.items():
        assert str(ident) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(ident)].items() if k in row and v!=''})
        row.update(TemplateID=str(ident),Group=str(ident),TimeCover='1',StackResetTime='1',
          StackSameIdSameCaster='2' if ident==20421 else '1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
          InitStackCount='1',MaxStackCount='2' if ident==20421 else '1',RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='1',
          OnAppendID=str(on_append),AfterStackID=str(after_stack))
        ar.append([row[k] for k in ah])
    for name,h,rs,enc in [('spell.txt',sh,sr,se),('spell_var.txt',vh,vr,ve),('aura.txt',ah,ar,ae)]:write_table(out/name,h,rs,enc)
    tree.write(out/'modifier_tree.mdf')
    report={'staged_only':True,'nodes':tree.added,'vars_added':vars_added,
      'basis':'Native passive slots2/3 use existing auto-equip pattern and rollback. Original WS chance/flat/coefficient/duration values retained. C#20422 accuracy4/6/8/10 and20423 max-defense-3/-5/-7/-10 fill only previously unused runeX3. Ice distinguishes players, normal monsters and bosses.',
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')}}
    (out/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'output':str(out),'nodes':len(tree.added),'vars':len(vars_added)}))
if __name__=='__main__':main()
