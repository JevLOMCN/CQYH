"""Restore moving, owner-centered Demon Blade pulses and native inscriptions."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')

def main():
    out=BASE/'rogue-blades-candidate';out.mkdir(exist_ok=True)
    setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Rogue_Blades');tree.link(n,yes=yes,no=no);return n
    timer=node(0,265,((1,'X1'),1000,-1));pulse=node(0,61,(15470,0,0))
    armor=node(0,14,(9,node(1,8,((2,'X2'),0,0)),0))
    bleeding=node(1,48,(15473,0,0),yes=node(1,4,(15474,0,10000)))
    damage=tree.chain([node(1,1,((2,'X2'),(1,'X1'),0)),node(1,22,(2,4095,0),yes=node(1,8,(5000,0,0)))])
    sh,sr,se=read_table(setting/'spell.txt');changes=[]
    for row in sr:
        if len(row)<len(sh):continue
        sid=row[sh.index('SpellCommonAttribute.ID')];values={}
        if sid=='1547':
            rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')])
            cleanup=[node(0,60,(15470+i,0,0)) for i in range(4)]
            values={'OnCast':str(tree.chain(cleanup+[node(0,69,(15470+rune,0,(1,'X1')))]))}
        elif sid=='15470':
            values={'OnCast':'103','RangeType':'7','RangeParam1':'3','RangeParam2':'0','LockType':'0',
                'MaxTargetCount':'9','TargetObjectType':'3','TargetRelationship':'4','BeforeEffect':str(damage),'AfterEffect':str(bleeding)}
        if values:
            for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
            changes.append({'id':sid,'fields':values})
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in range(15470,15475):
        assert str(sid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group=str(sid),Category='1' if sid!=15474 else '2',Type='0',TimeCover='0',
            StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',Interval='1000',Delay='1000',
            Duration='8000',OnAppendID=str(tree.chain([node(0,265,((1,'X1'),1000,-1)),armor]) if sid==15472 else timer),OnRemoveID='0',OnTimeupID=str(pulse))
        if sid==15474:
            row.update(Duration='10000',Delay='500',OnAppendID='0',OnTimeupID=str(node(0,63)),EffectValue='4',EffectValueX='0',EffectPct='0',EffectPctX='3',AttackType='4',IgnoreDefense='1',MaxStackCount='5',StackSameIdSameCaster='2')
        ar.append([row[k] for k in ah])
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);tree.write(out/'modifier_tree.mdf')
    vh,vr,ve=read_table(setting/'spell_var.txt')
    for row in vr:
        if len(row)>=len(vh) and row[vh.index('ID')]=='15470' and row[vh.index('Level')].isdigit():
            assert 'X3' not in row
            i=next(i for i in range(1,13) if not row[vh.index('Variable'+str(i))])
            row[vh.index('Variable'+str(i))]='X3';row[vh.index('Value'+str(i))]=str(2000+1000*int(row[vh.index('Level')]))
    write_table(out/'spell_var.txt',vh,vr,ve);shutil.copy2(setting/'missile.txt',out/'missile.txt')
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')},
        'changes':changes,'nodes':tree.added,'basis':'Preserve actual WS1547X1 lifetime8s/11s and native15470X1 coefficient/X2 flat damage at current rank. Reference owner-centered3x3 pulse each1s, matching client15470..73 presentation. Armor inscription uses existing nativeX2 negative damage percentage. Bleed reference15474:4+0.5 attack per tick at rank3,10s/1s with0.5s first delay, up to5stacks.',
        'reconstruction':'Monster pulse bonus50% restores the client-described extra monster damage without an authoritative numeric coefficient; explicit reconstructed balance, not official recovery. Bleed coefficients use reference2000/3000/4000/5000 by rank.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
