"""Scatter geometry and native burn, splash and repeat-protection effects."""
from pathlib import Path
import csv,io,json,hashlib,re
from native_config import Modifiers,read_table,write_table
from catalog import ROOT,crypto
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    source=BASE/'archer-rapid-candidate';out=BASE/'archer-effects-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Archer_ShotEffects');tree.link(n,yes=yes,no=no);return n
    # Derive numeric aura attribute keys from the checked-in native enum.
    header=(Path(__file__).resolve().parents[2]/'Common/define/attribute_def.h').read_text(encoding='utf-8')
    body=re.search(r'\benum AURA_ATTR_TYPE\s*\{([^}]+)',header).group(1)
    names=re.findall(r'^\s*(aat\w+)\s*(?:=\s*(-?\d+))?\s*,',body,re.M);values={};value=-1
    for name,explicit in names:value=int(explicit) if explicit else value+1;values[name]=value
    assert values['aatCategory']==0
    hp_tick=node(0,63)
    spirit_tick=tree.chain([node(0,63),node(0,256)])
    mana_snapshot=node(0,129,(values['aatEffectValue'],(4,'X4'),0))
    slow=tree.chain([node(0,2,(18,(2,'X2'),0)),node(0,2,(19,(2,'X2'),0))])
    # Only subsequent Assault hits are reduced, after the initial real damage.
    protection=node(1,8,(-5000,0,0));protect_check=node(1,36,(2048,65535,0),yes=protection)
    protect_append=node(0,14,(9,protect_check,0))
    apply_protect=node(1,22,(1,4095,0),yes=node(1,4,(20480,0,5000)))
    assault_after={}
    for rune in range(5):
        parts=[node(1,22,(1,4095,0),yes=node(1,4,(20480,0,5000)))]
        if rune==1:parts.append(node(1,12,(20481,0,0)))
        if rune==3:parts.append(node(1,4,(20481,0,10000)))
        assault_after[rune]=tree.chain(parts)
    pierce_after={1:node(1,4,(20500,0,10000)),2:node(1,4,(20501,0,(4,'X4')))}
    scatter=node(1,1,((1,'X1'),(2,'X2'),0))
    rain=node(1,1,((2,'X2'),(1,'X1'),0))
    splash=node(1,1,((2,'X2'),(1,'X1'),0))
    sh,sr,se=read_table(source/'spell.txt')
    for row in sr:
        if len(row)<len(sh):continue
        ident=row[sh.index('SpellCommonAttribute.ID')];rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')]) if row[sh.index('SpellCommonAttribute.RuneSlotID')].isdigit() else -1
        if ident=='2045':
            v={'BeforeEffect':str(rain if rune==3 else scatter)}
            if rune!=3:v.update(RangeType='2',RangeParam1='1024',RangeParam2='0',RangeParam3='90')
            else:v.update(LockType='3')
        elif ident=='2048':v={'AfterEffect':str(assault_after[rune])}
        elif ident=='20481':v={'BeforeEffect':str(splash),'OnCast':'103'}
        elif ident=='2050' and rune in pierce_after:v={'AfterEffect':str(pierce_after[rune])}
        else:continue
        for k,value in v.items():row[sh.index('SpellCommonAttribute.'+k)]=value
    vh,vr,ve=read_table(source/'spell_var.txt');added=[]
    for row in vr:
        if len(row)<len(vh) or not row[vh.index('Level')].isdigit():continue
        sid=row[vh.index('ID')];rune=int(row[vh.index('RuneSlotID')]);rank=int(row[vh.index('Level')]);new=[]
        if sid=='2045' and rune!=3:new=[('X1',[15,20,25,30][rank]),('X2',[10000,11000,12000,13000][rank] if rune==2 else 10000)]
        if sid=='2048' and rune==3:
            tick=next(int(row[vh.index('Value'+str(i))]) for i in range(1,13) if row[vh.index('Variable'+str(i))]=='X2');new=[('X4',-tick)]
        if sid=='2050' and rune==2:new=[('X4',6000+1000*rank)]
        for var,val in new:
            assert var not in row
            i=next(i for i in range(1,13) if not row[vh.index('Variable'+str(i))]);row[vh.index('Variable'+str(i))]=var;row[vh.index('Value'+str(i))]=str(val);added.append((sid,rune,rank,var,val))
    ah,ar,ae=read_table(source/'aura.txt');keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for ident in (20480,20481,20500,20501):
        assert not any(len(r)>=len(ah) and r[ah.index('TemplateID')]==str(ident) for r in ar)
        r={k:'0' for k in ah};r.update({k:v for k,v in client[str(ident)].items() if k in r and v!=''})
        r.update(TemplateID=str(ident),Group=str(ident),Category='2',TimeCover='0',StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='1')
        if ident==20480:r.update(Category='1',OnAppendID=str(protect_append),Duration='5000')
        if ident in (20481,20500):
            r.update(OnAppendID=str(mana_snapshot if ident==20481 else 0),OnTimeupID=str(spirit_tick if ident==20481 else hp_tick),Duration='10000',Delay='2000' if ident==20481 else '500',Interval='2000',EffectValue='0',EffectValueX='2',EffectPct='0',EffectPctX='0',IgnoreDefense='1')
        if ident==20501:r.update(OnAppendID=str(slow),Duration='6000')
        ar.append([r[k] for k in ah])
    for name,h,rs,enc in [('spell.txt',sh,sr,se),('spell_var.txt',vh,vr,ve),('aura.txt',ah,ar,ae)]:write_table(out/name,h,rs,enc)
    tree.write(out/'modifier_tree.mdf')
    manifest={'staged_only':True,'nodes':tree.added,'variables_added':added,
      'basis':'Scatter native90-degree sector,8grids,3/4targets follows reference shape; missing flat15/20/25/30 and rune2 coefficients follow reference child damage. Arrow Rain retains existing ground area/X1 coefficient/X2 flat and does not gain souls. Assault splash uses actual child20481 existing X1 coefficient/X2 flat; Spirit Break uses existing X2 flat HP+MP per tick,10s/2s reference cadence. Piercing burn uses existing X2; slow uses existing X2 percentage and reference6s+rank seconds. No direct test HP writes.',
      'reconstructed_balance':'Repeat Assault player protection uses native aura20480 for5s,50% subsequent-hit reduction. Reference buff has no working reduction coefficient;50% is an explicit reconstruction, not official recovered data.',
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')}}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(str(out))
if __name__=='__main__':main()
