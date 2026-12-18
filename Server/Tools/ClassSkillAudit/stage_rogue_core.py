"""Stage native Blink, Stealth lifecycle and Precision without editing legacy nodes."""
from pathlib import Path
import csv,hashlib,io,json,re,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')

def main():
    out=BASE/'rogue-core-candidate';out.mkdir(exist_ok=True)
    setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0,label='Rogue_Core'):
        n=tree.node(kind,key,params,label);tree.link(n,yes=yes,no=no);return n
    def chain(ids):return tree.chain(ids)
    stealth_ids=(15320,15321,15323,15325)
    remove=chain([node(0,60,(sid,0,0)) for sid in stealth_ids])
    cast_break=node(0,83,(1532,65535,0),no=node(0,83,(1538,65535,0),no=remove))
    reveal=node(0,267,(2,0,0),yes=remove)
    speed_hidden=node(0,2,(18,(2,'X2'),0))
    stealth_append={sid:chain([node(0,224),node(0,265,((1,'X1'),125,-1)),node(0,14,(14,cast_break,0))]+([speed_hidden] if sid==15321 else [])) for sid in stealth_ids}
    burst_effect=chain([node(1,8,(0,(2,'X2'),0)),node(1,6,(15326,0,1500)),node(1,42,(15324,0,0))])
    burst_append=node(0,14,(8,burst_effect,0))
    burst_after_stealth=node(0,117,yes=node(0,69,(15324,0,6000)))
    stealth_roots={}
    for rune,sid in enumerate(stealth_ids):
        add=node(0,69,(sid,0,(1,'X1')))
        if rune==3:add=chain([add,node(0,35,(0,(2,'X2'),0))])
        # Mark blocks the stealth state itself; do not advertise a visible
        # Stealth aura after the native invisibility modifier was rejected.
        for mark in reversed(range(20440,20444)):add=node(0,67,(mark,0,1),no=add)
        stealth_roots[rune]=add
    blink=node(0,266)
    rabbit=chain([node(0,2,(18,(2,'X2'),0)),node(0,2,(19,(2,'X2'),0))])
    rabbit_cast=chain([node(0,266),node(0,69,(15370,0,(1,'X1')))])
    precision_auto=node(0,142,(3,1534,0),no=node(0,192,(3,0,0)))
    precision_equip={}
    for rune in range(6):
        flat=node(1,8,(0,(2,'X2'),0))
        monster=node(1,22,(2,4095,0),yes=flat)
        basic=node(1,36,(1530,65535,0),yes=monster)
        parts=[node(0,1,(20,(1,'X1'),0)),node(0,17,(8,basic,0))]
        if rune==2:parts.extend([node(0,1,(12,(3,'X3'),0)),node(0,1,(13,(4,'X4'),0))])
        precision_equip[rune]=chain(parts)
    sh,sr,se=read_table(setting/'spell.txt');changes=[]
    for row in sr:
        if len(row)<len(sh) or not row[sh.index('SpellCommonAttribute.ID')].isdigit():continue
        sid=int(row[sh.index('SpellCommonAttribute.ID')]);rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')])
        if sid==1532:values={'OnCast':str(stealth_roots[rune])}
        elif sid==1537:values={'OnCast':str(rabbit_cast if rune==3 else blink),'LockType':'3','IgnoreClientTarget':'1','IgnoreObstacle':'1','RangeType':'11'}
        elif sid==1534:values={'OnLearn':str(precision_auto),'OnEquip':str(precision_equip[rune])}
        else:continue
        for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
        changes.append({'spell':sid,'rune':rune,'fields':values})
    vh,vr,ve=read_table(setting/'spell_var.txt');variables=[]
    for row in vr:
        if len(row)<len(vh) or not row[vh.index('Level')].isdigit():continue
        sid=row[vh.index('ID')];rune=int(row[vh.index('RuneSlotID')]);rank=int(row[vh.index('Level')]);new=[]
        if sid=='1537':new=[('satMaxGrids',3+rank+(rune==2)),('satMaxDistance',(3+rank+(rune==2))*128)]
        if sid=='1534' and rune==2:
            lower=next(int(row[vh.index('Value'+str(i))]) for i in range(1,13) if row[vh.index('Variable'+str(i))]=='X3')
            new=[('X4',-lower)]
        for variable,value in new:
            assert variable not in row
            i=next(i for i in range(1,13) if not row[vh.index('Variable'+str(i))]);row[vh.index('Variable'+str(i))]=variable;row[vh.index('Value'+str(i))]=str(value)
            variables.append((sid,rune,rank,variable,value))
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in (*stealth_ids,15324,15326,15370):
        assert str(sid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group='1532' if sid in stealth_ids else str(sid),Category='1',Type='0',TimeCover='0',
            StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',Interval='0',OnAppendID='0',OnRemoveID='0',OnTimeupID='0')
        if sid in stealth_ids:
            row.update(OnAppendID=str(stealth_append[sid]),OnTimeupID=str(reveal),Duration='11000',Interval='125',Delay='125')
            if sid==15323:row['OnRemoveID']=str(burst_after_stealth)
        elif sid==15324:row.update(OnAppendID=str(burst_append),Duration='6000')
        elif sid==15326:row['Duration']='1500'
        elif sid==15370:row.update(OnAppendID=str(rabbit),Duration='5000')
        ar.append([row[k] for k in ah])
    for name,h,rs,e in [('spell.txt',sh,sr,se),('spell_var.txt',vh,vr,ve),('aura.txt',ah,ar,ae)]:write_table(out/name,h,rs,e)
    tree.write(out/'modifier_tree.mdf');shutil.copy2(setting/'missile.txt',out/'missile.txt')
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')},
        'nodes':tree.added,'changes':changes,'variables_added':variables,
        'basis':'Blink reference3/4/5/6 grids and Shapeshift+1; preserve native rank MP/CD values. Native grid/region relocation sends real WS44 and does not remove the executing caster. Stealth durations preserve actual WS rankX1 (including rune3); running and successful item use break only Rogue stealth IDs, walking and Coldblood do not. Reference nearby reveal is non-allied players at Chebyshev distance<3, not ordinary NPCs. Precision uses nativeX1 accuracy, X2 monster-normal-attack flat bonus, and Chaos runeX3 negative lower/X4 mirrored positive upper.',
        'reconstruction':'Blood Hide uses existing WSX2 as the fixed next-hit bonus and reference15326 afterimage presentation aura. C# buff has a percentage layout; this fixed native parameter interpretation is explicit and is not claimed to be official recovered balance.',
        'remaining':'Blink Calamity/FirePath effects and additional Precision inscriptions/kill triggers, Critical/FlameDragon/FireScythe chain, Poison, Coldblood guarantee, smoke, guard summon, blades and declaration still require the following Rogue stages. This candidate is not the complete Rogue acceptance.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
