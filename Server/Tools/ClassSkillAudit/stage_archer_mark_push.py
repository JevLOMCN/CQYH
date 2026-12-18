"""Restore tactical marks and the documented knockback-shot contracts."""
from pathlib import Path
import csv,io,json,hashlib
from native_config import Modifiers,read_table,write_table
from catalog import ROOT,crypto
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    source=BASE/'archer-focus-candidate';out=BASE/'archer-mark-push-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0,name='Archer_MarkPush'):
        n=tree.node(kind,key,params,name);tree.link(n,yes=yes,no=no);return n
    pct=node(1,8,((3,'X3'),0,0));flat=node(1,8,(0,(4,'X4'),0))
    bow=node(1,26,(12,0,0),yes=flat);tree.link(pct,next=bow)
    player=node(1,116,(1,4095,0),yes=pct)
    hp=node(1,70,(0,(2,'X2'),0));hp_cd=node(1,6,(20446,0,1000));tree.link(hp,next=hp_cd)
    no_cd=node(1,48,(20446,0,0),no=hp)
    victim_player=node(1,22,(1,4095,0),yes=no_cd)
    healer=node(1,116,(1,4095,0),yes=victim_player)
    mark_append={}
    mark_roots={}
    for rune in range(4):
        parts=[node(0,14,(9,player,0))]
        if rune==2:parts.append(node(0,14,(11,healer,0)))
        mark_append[20440+rune]=tree.chain(parts)
        roots=[node(0,9,(20440+rune,0,(1,'X1')))]
        if rune==1:
            slow=node(0,9,(20444,0,(2,'X2')));roots.append(node(0,85,(1,4095,0),yes=slow))
        if rune==3:
            daze=node(0,9,(20445,0,15000));roots.extend([node(0,85,(1,4095,0),yes=daze),node(0,205,(20440,0,0))])
        mark_roots[rune]=tree.chain(roots)
    daze_hit=node(1,4,(20445,0,15000));normal_daze=node(1,44,no=daze_hit)
    daze_scan=tree.chain([node(0,70),node(0,170)])
    push_roots={}
    for rune in range(4):
        immunity=node(1,4,(20462,0,10000));after=[node(1,22,(1,4095,0),yes=immunity)]
        if rune==2:after.append(node(1,4,(20461,0,(2,'X2'))))
        if rune==3:
            lethal=node(1,11,(10000,0,0));normal=node(1,44,no=lethal)
            npc=node(1,22,(2,4095,0),yes=normal);after.append(node(1,2,((2,'X2'),0,0),yes=npc))
        pushed=tree.chain(after)
        push=node(1,3,((1,'X1'),3,1),yes=pushed)
        push_roots[rune]=node(1,69,(20462,0,0),no=push)
    push_bonus=node(1,1,((2,'X2'),10000,0))
    push_base=node(1,1,(0,10000,0))
    sh,sr,se=read_table(source/'spell.txt')
    for row in sr:
        if len(row)<len(sh):continue
        ident=row[sh.index('SpellCommonAttribute.ID')]
        if ident=='2044':values={'OnCast':str(mark_roots[int(row[sh.index('SpellCommonAttribute.RuneSlotID')])])}
        elif ident=='20440':values={'OnCast':str(daze_scan),'OnExCast1':'0','LockType':'3','RangeType':'7','RangeParam1':'3','MaxTargetCount':'25','TargetObjectType':'2','AfterEffect':str(normal_daze),'BeforeEffect':'0'}
        elif ident=='2046':
            rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')]);values={'AfterEffect':str(push_roots[rune])}
            values['BeforeEffect']=str(push_bonus if rune==1 else push_base)
        else:continue
        for key,val in values.items():row[sh.index('SpellCommonAttribute.'+key)]=val
    vh,vr,ve=read_table(source/'spell_var.txt');added=[]
    for row in vr:
        if len(row)<len(vh) or row[vh.index('ID')]!='2044':continue
        rank=int(row[vh.index('Level')]);rune=int(row[vh.index('RuneSlotID')])
        for var,value in [('X3',[400,600,800,1000][rank]),('X4',[5,7,9,12][rank])]:
            if var in row:continue
            i=next(i for i in range(1,13) if not row[vh.index('Variable'+str(i))])
            row[vh.index('Variable'+str(i))]=var;row[vh.index('Value'+str(i))]=str(value);added.append({'rune':rune,'rank':rank,var:value})
    ah,ar,ae=read_table(source/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>ah.index('TemplateID')}
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    slow=tree.chain([node(0,1,(18,188,0)),node(0,1,(19,188,0))])
    stun=node(0,11)
    for ident in (*range(20440,20447),20461,20462):
        assert str(ident) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(ident)].items() if k in row and v!=''})
        row.update(TemplateID=str(ident),Group=str(ident),Category='2',TimeCover='1',StackResetTime='1',
          StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='1' if ident in mark_append else '3',
          StackSameTypeDiffCaster='1' if ident in mark_append else '3',InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='1')
        row['OnAppendID']=str(mark_append.get(ident,slow if ident in (20444,20461) else stun if ident==20445 else 0))
        if ident in (20446,20462):row.update(Category='0',HiddenToSelf='1',HiddenToClient='1',CanDispel='0')
        ar.append([row[k] for k in ah])
    for name,h,rs,enc in [('spell.txt',sh,sr,se),('spell_var.txt',vh,vr,ve),('aura.txt',ah,ar,ae)]:write_table(out/name,h,rs,enc)
    tree.write(out/'modifier_tree.mdf')
    report={'staged_only':True,'nodes':tree.added,'vars_added':added,
      'basis':'Mark lifetime/X2 slow/heal and existing rune2X4 retained. Missing percent and flat bonus parameters filled from C#20440..43. Player sources gain percent; bow gains flat. Spirit drain uses actual aura20446 for per-attacker1s interval. Daze targets the marked player and nearby normal NPCs. Native mark application removes cmi224 invisibility auras and rejects new ones.',
      'push':'ExistingX1 grid distance; reference3 frames/grid using explicit modifier3 mode1. Real-player10s immunity uses20462, wind usesexistingX2 slow duration; Piercing Yang rolls existingX2 only after successful push and excludes bosses. Lethal hit uses native damage effect, not direct HP writes.',
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')}}
    (out/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'output':str(out),'nodes':len(tree.added),'vars':len(added)}))
if __name__=='__main__':main()
