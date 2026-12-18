"""Extend the isolated veil/volley candidate with native Arrow Feather guard."""
from pathlib import Path
import csv,io,json,hashlib
from native_config import Modifiers,read_table,write_table
from catalog import ROOT,crypto
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    source=BASE/'archer-veil-volley-candidate';out=BASE/'archer-guard-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf');reduction=tree.node(1,8,((2,'X2'),0,0),'Archer_GuardReduction')
    append={};roots={}
    for rune in range(3):
        checks=[tree.node(1,36,(sid,65535,0),'Archer_NoCounterRecursion') for sid in (20521,20522,20523)]
        player=tree.node(1,116,(1,4095,0),'Archer_PlayerAttackerOnly')
        counter=tree.node(1,39,(20521+rune,0,0),'Archer_GuardCounterattack')
        for left,right in zip(checks,checks[1:]+[player]):tree.link(left,no=right)
        tree.link(player,yes=counter)
        append[20520+rune]=tree.chain([tree.node(0,14,(9,reduction,0),'Archer_GuardDamageRegister'),tree.node(0,14,(11,checks[0],0),'Archer_GuardCounterRegister')])
        roots[rune]=tree.chain([*(tree.node(0,60,(a,0,0),'Archer_ReplaceOwnGuard') for a in (20520,20521,20522)),tree.node(0,69,(20520+rune,0,(1,'X1')),'Archer_GuardState')])
    attack=tree.node(1,1,((1,'X1'),(3,'X3'),0),'Archer_CounterDamage')
    slow=tree.node(1,4,(10364,0,(2,'X2')),'Archer_CounterWalkOnly')
    sh,sr,se=read_table(source/'spell.txt')
    for row in sr:
        if len(row)<len(sh):continue
        ident=row[sh.index('SpellCommonAttribute.ID')]
        if ident=='2052':values={'OnCast':str(roots[int(row[sh.index('SpellCommonAttribute.RuneSlotID')])])}
        elif ident in ('20521','20522','20523'):
            values={'BeforeEffect':str(attack),'AfterEffect':str(slow),'SelfCoolDown':'1000','GroupCoolDown':'','LockType':'1','CasterCCLimitBits':'0'}
        else:continue
        for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
    vh,vr,ve=read_table(ROOT/'setting/spell_var.txt');vars_changed=[]
    rates={0:[1000,1300,1500,2000],1:[1000,1200,1500,2000],2:[2000,2500,3000,3500]}
    for row in vr:
        if len(row)<len(vh) or row[vh.index('ID')]!='2052':continue
        assert 'X2' not in row
        index=next(i for i in range(1,13) if row[vh.index('Variable'+str(i))]=='')
        rune=int(row[vh.index('RuneSlotID')]);level=int(row[vh.index('Level')]);rate=-rates[rune][level]
        row[vh.index('Variable'+str(index))]='X2';row[vh.index('Value'+str(index))]=str(rate)
        vars_changed.append({'spell':2052,'rune':rune,'rank':level,'X2':rate})
    ah,ar,ae=read_table(source/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>ah.index('TemplateID')}
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for ident in range(20520,20523):
        assert str(ident) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(ident)].items() if k in row and v!=''})
        row.update(TemplateID=str(ident),Category='1',TimeCover='1',StackResetTime='1',
          StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
          InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='1',OnAppendID=str(append[ident]))
        ar.append([row[k] for k in ah])
    for name,h,rs,enc in [('spell.txt',sh,sr,se),('spell_var.txt',vh,vr,ve),('aura.txt',ah,ar,ae)]:write_table(out/name,h,rs,enc)
    tree.write(out/'modifier_tree.mdf')
    report={'staged_only':True,'new_nodes':tree.added,'vars_added':vars_changed,
      'basis':'Existing WS X1 guard lifetime, counter child X1 flat/X3 coefficient/X2 walk-only duration retained. C#20520..22 rank reduction coefficients imported into previously unused rootX2. Native event9 modifies incoming effect; event11 counterattacks players only, excludes all counter child IDs, and children have1s interval.',
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')}}
    (out/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'output':str(out),'nodes':len(tree.added),'rank_vars':len(vars_changed)}))
if __name__=='__main__':main()
