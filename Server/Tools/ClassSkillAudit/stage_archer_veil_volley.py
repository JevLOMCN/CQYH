"""Restore the missing volley and reactive night veil using native events."""
from pathlib import Path
import csv,io,json,hashlib
from native_config import Modifiers,read_table,write_table
from catalog import ROOT,crypto
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    out=BASE/'archer-veil-volley-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(ROOT/'setting/modifier_tree.mdf')
    # Incoming attack callbacks keep their event owner's root rank. The child
    # uses its own cooldown, avoiding recursive or repeated invisible refresh.
    cooldown=tree.node(1,69,(20582,0,0),'Archer_VeilCooldownCheck')
    trigger=tree.node(1,38,(20580,0,0),'Archer_VeilSelfTrigger');tree.link(cooldown,no=trigger)
    register=tree.node(0,14,(11,cooldown,0),'Archer_VeilHurtRegister')
    invis=tree.node(0,224,name='Archer_VeilInvisible')
    remove=tree.node(0,60,(20583,0,0),'Archer_BreakInvisibility')
    conditions=[]
    for sid in (2040,2041,2044,2045,2046,2047,2048,2050,2053,2054,2055,2056,2059):
        check=tree.node(0,83,(sid,65535,0),'Archer_AttackBreakCheck');tree.link(check,yes=remove);conditions.append(check)
    attack_checks=tree.chain(conditions)
    invis_register=tree.node(0,14,(13,attack_checks,0),'Archer_VeilAttackRegister')
    invisible_append=tree.chain([invis,invis_register])
    child_nodes=[tree.node(0,69,(20583,0,1500),'Archer_ShortInvisibility'),tree.node(0,69,(20582,0,11000),'Archer_VeilTriggerCooldown')]
    for rune,buff in ((2,20585),(3,20587)):
        check=tree.node(0,226,(2058,rune,0),'Archer_VeilRuneCheck')
        add=tree.node(0,69,(buff,0,3100),'Archer_VeilEvasionBurst');tree.link(check,yes=add);child_nodes.append(check)
    child=tree.chain(child_nodes)
    variants={0:20580,1:20581,2:20584,3:20586};roots={}
    for rune,aura in variants.items():
        roots[rune]=tree.node(0,69,(aura,0,(2,'X2') if rune==1 else (1,'X1')),'Archer_NightVeilState')
    appended={20580:register,20581:tree.chain([tree.node(0,1,(21,2,0),'Archer_VeilAgility'),tree.node(0,1,(22,1000,0),'Archer_VeilMagicEvasion'),tree.node(0,14,(11,cooldown,0),'Archer_ExtendedVeilHurtRegister')]),
      20583:invisible_append,20584:tree.chain([tree.node(0,1,(21,(2,'X2'),0),'Archer_ReedAgility'),tree.node(0,14,(11,cooldown,0),'Archer_ReedHurtRegister')]),
      20585:tree.node(0,1,(21,1000,0),'Archer_AgilityBurst'),
      20586:tree.chain([tree.node(0,1,(22,(2,'X2'),0),'Archer_ReedMagicEvasion'),tree.node(0,14,(11,cooldown,0),'Archer_ReedMagicHurtRegister')]),
      20587:tree.node(0,1,(22,1000,0),'Archer_MagicEvasionBurst')}
    sh,sr,se=read_table(ROOT/'setting/spell.txt');changed=[]
    for row in sr:
        if len(row)<len(sh):continue
        ident=row[sh.index('SpellCommonAttribute.ID')];rune=row[sh.index('SpellCommonAttribute.RuneSlotID')]
        if ident=='2053':
            values={'OnExCast1':'103','BeforeEffect':'16931'}
        elif ident=='2058':
            assert row[sh.index('SpellCommonAttribute.OnCast')]=='0'
            values={'OnCast':str(roots[int(rune)])}
        elif ident=='20580':
            values={'OnCast':str(child),'CastType':'1','LockType':'0','TargetRelationship':'1','SelfCoolDown':'11000','GroupCoolDown':'','CasterCCLimitBits':'0','InitialCostValue':'0'}
        else:continue
        for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
        changed.append({'spell':int(ident),'rune':int(rune),'fields':values})
    ah,ar,ae=read_table(ROOT/'setting/aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>ah.index('TemplateID')}
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for ident in range(20580,20588):
        assert str(ident) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(ident)].items() if k in row and v!=''})
        row.update(TemplateID=str(ident),Category='1',TimeCover='1',StackResetTime='1',
           StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
           InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='1',OnAppendID=str(appended.get(ident,0)))
        ar.append([row[k] for k in ah])
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);tree.write(out/'modifier_tree.mdf')
    report={'staged_only':True,'changes':changed,'nodes':tree.added,
      'basis':'Volley uses existing900ms ex-cast and existing X1 damage coefficient, without replacing MP/CD/prepare values. Night veil uses actual WS aura IDs, existing X1 duration / rune1 X2 longer duration; C# short invisibility1500ms and burst3100ms/1000 attributes.',
      'reconstruction':'Blooming rune pre-state +2 agility/+1000 magic evasion uses the corresponding other two rune magnitudes because the source buff lacks those advertised values. Explicitly reconstructed, not recovered official balance.',
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')}}
    (out/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'output':str(out),'nodes':len(tree.added),'changed':len(changed)}))
if __name__=='__main__':main()
