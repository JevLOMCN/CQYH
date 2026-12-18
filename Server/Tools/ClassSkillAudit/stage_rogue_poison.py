"""Restore Poison coating, actual normal-hit triggers, slow and periodic damage."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
COAT=(15330,15332,15334,15335,15338,15300)

def main():
    out=BASE/'rogue-poison-candidate';out.mkdir(exist_ok=True)
    setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Rogue_Poison');tree.link(n,yes=yes,no=no);return n
    append={};roots={}
    for rune,aid in enumerate(COAT):
        slow=node(1,4,(15333 if rune==1 else 15331,0,(2,'X2')))
        effects=[slow]
        if rune==3:effects.append(node(1,4,(15336,0,6000)))
        if rune==4:effects.append(node(1,4,(15339,0,10000)))
        elif rune!=5:
            dot=node(1,44,no=node(1,4,(15304,0,5000)))
            effects.append(node(1,22,(2,4095,0),yes=dot))
        else:effects.append(node(1,22,(2,4095,0),yes=node(1,12,(15336,0,0))))
        effect=tree.chain(effects)
        callback=node(1,36,(1530,65535,0),yes=node(1,2,((1,'X1'),0,0),yes=effect))
        append[aid]=node(0,14,(4,callback,0))
        roots[rune]=tree.chain([*[node(0,60,(other,0,0)) for other in COAT],node(0,69,(aid,0,1800000))])
    slow=node(0,71);eagle=tree.chain([node(0,71),node(0,1,(21,(3,'X3'),0))]);tick=node(0,63)
    sh,sr,se=read_table(setting/'spell.txt');changes=[]
    for row in sr:
        if len(row)<len(sh):continue
        sid=row[sh.index('SpellCommonAttribute.ID')];values={}
        if sid=='1533':values={'OnCast':str(roots[int(row[sh.index('SpellCommonAttribute.RuneSlotID')])])}
        elif sid=='15336':values={'OnCast':'103','RangeType':'7','RangeParam1':'3','RangeParam2':'0','LockType':'1','BeforeEffect':str(node(1,1,(0,(3,'X3'),0))),'IgnoreDefRate':'10000','TargetObjectType':'2','TargetRelationship':'4','MaxTargetCount':'9'}
        if values:
            for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
            changes.append({'id':sid,'rune':row[sh.index('SpellCommonAttribute.RuneSlotID')],'fields':values})
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in (*COAT,15331,15333,15304,15336,15337,15339):
        assert str(sid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group=str(sid),Category='1' if sid in COAT else '2',Type='0',TimeCover='0',
            StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',Interval='0',Delay='0',
            Duration='1000',OnAppendID='0',OnRemoveID='0',OnTimeupID='0')
        if sid in COAT:row.update(Duration='1800000',OnAppendID=str(append[sid]))
        elif sid in (15331,15333,15337):row.update(Duration='6000' if sid==15337 else '1000',OnAppendID=str(eagle if sid==15333 else slow))
        elif sid==15336:row['Duration']='6000'
        else:
            row.update(Duration='10000' if sid==15339 else '5000',Interval='2000' if sid==15339 else '1000',Delay='2000' if sid==15339 else '1000',
                OnTimeupID=str(tick),EffectValue='0' if sid==15339 else '3',EffectValueX='3' if sid==15339 else '0',EffectPct='0',EffectPctX='0',AttackType='4',IgnoreDefense='1',MaxStackCount='1' if sid==15339 else '3',StackSameIdSameCaster='2' if sid==15304 else '1')
        ar.append([row[k] for k in ah])
    # Finish the preceding blade inscription's lower-rank coefficients and
    # real stacking policy; a MaxStackCount alone does not enable stacking.
    for row in ar:
        if len(row)>=len(ah) and row[ah.index('TemplateID')]=='15474':
            for key,value in {'StackSameIdSameCaster':'2','EffectPct':'0','EffectPctX':'3'}.items():row[ah.index(key)]=value
    vh,vr,ve=read_table(setting/'spell_var.txt')
    for row in vr:
        if len(row)>=len(vh) and row[vh.index('ID')]=='15470' and row[vh.index('Level')].isdigit():
            assert 'X3' not in row
            i=next(i for i in range(1,13) if not row[vh.index('Variable'+str(i))])
            row[vh.index('Variable'+str(i))]='X3';row[vh.index('Value'+str(i))]=str(2000+1000*int(row[vh.index('Level')]))
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);write_table(out/'spell_var.txt',vh,vr,ve);tree.write(out/'modifier_tree.mdf')
    shutil.copy2(setting/'missile.txt',out/'missile.txt')
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')},'changes':changes,'nodes':tree.added,
        'basis':'Preserve actual WSX1 chance/X2 slow duration, EagleX3 agility and BloodX3 tick damage. Reference coating1800000ms, normalNPC poison15304 fixed3 damage/1s/5s/max3stacks, excludesBoss; Blood10s/2s/nonstacking works on players. Coatings replace one another. Constraint15336 marker6s. StarBurst uses actual hidden15336 and its nativeX3 damage.',
        'remaining':'Constraint reactive paralysis and restricted skills, Heart summon damage bonus and StarBurst shortened coating duration require the following stage; not complete inscription acceptance.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
