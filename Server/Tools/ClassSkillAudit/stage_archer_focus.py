"""Restore individual Arrow Soul visuals, consumption and idle regeneration."""
from pathlib import Path
import csv,io,json,hashlib
from native_config import Modifiers,read_table,write_table
from catalog import ROOT,crypto
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    source=BASE/'archer-precision-double-candidate';out=BASE/'archer-focus-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    def cond(kind,key,params,yes=0,no=0):
        n=tree.node(kind,key,params,'Archer_FocusCheck');tree.link(n,yes=yes,no=no);return n
    advance={};equip={}
    for rune in range(4):
        ids=list(range(20514,20518)) if rune==1 else list(range(20510,20514));cap=3 if rune==3 else 4
        ladder=tree.node(0,69,(ids[0],0,(1,'X1')),'Archer_FirstSoul')
        for i in range(cap-1):
            add=tree.node(0,69,(ids[i+1],0,(1,'X1')),'Archer_NextSoul')
            ladder=cond(0,67,(ids[i],ids[i],1),yes=add,no=ladder)
        advance[rune]=cond(0,67,(ids[cap-1],ids[cap-1],1),no=ladder)
        consume=tree.node(1,42,(0,31,0),'Archer_ConsumeSouls')
        extra=tree.node(1,12,(20511+rune,0,0),'Archer_FocusBonusShot')
        full=[consume]
        if rune==1:full.append(tree.node(1,6,(20518,0,10000),'Archer_HunterUpperAttack'))
        full.append(extra);tree.chain(full)
        advance_hit=tree.node(1,139,(advance[rune],0,0),'Archer_GainSoulOnHit')
        full_check=cond(1,48,(ids[cap-1],0,0),yes=consume,no=advance_hit)
        refresh=tree.node(1,6,(20519,0,(1,'X1')),'Archer_ResetIdleRegen')
        extra=tree.node(1,139,(advance[rune],0,0),'Archer_ClearMindExtraSoul')
        roll=cond(1,2,(2500,0,0),yes=extra)
        basic=cond(1,36,(2041,4,0),yes=roll);tree.link(basic,next=refresh);tree.link(full_check,next=basic)
        callback=0
        for sid in reversed((2041,2045,2050,20571,20572,20532,20533,20538,20539,20540,20541,20543)):
            callback=cond(1,36,(sid,7 if sid==2045 else 65535,0),yes=full_check,no=callback)
        equip[rune]=tree.chain([tree.node(0,17,(4,callback,0),'Archer_FocusHitRegister'),
          tree.node(0,69,(20519,0,(1,'X1')),'Archer_StartIdleRegen')])
    timer_default=tree.node(0,265,((1,'X1'),(3,'X3'),-1),'Archer_FocusRankTimer')
    timer_hunter=tree.node(0,265,((1,'X1'),(4,'X4'),-1),'Archer_HunterRankTimer')
    timer=cond(0,226,(2051,1,0),yes=timer_hunter,no=timer_default)
    regen=advance[0]
    for rune in (1,2,3):regen=cond(0,226,(2051,rune,0),yes=advance[rune],no=regen)
    auto=tree.node(0,192,(4,0,0),'Archer_AutoEquipFocus')
    learn=cond(0,142,(4,2051,0),no=auto)
    cleanup=tree.chain([tree.node(0,60,(0,31,0),'Archer_ClearSouls'),tree.node(0,60,(20519,0,0),'Archer_StopIdleRegen'),tree.node(0,60,(20518,0,0),'Archer_ClearHunterAttack')])
    damage=tree.node(1,1,((2,'X2'),(1,'X1'),0),'Archer_FocusDamage')
    monster_bonus=tree.node(1,1,(0,12500,0),'Archer_CondensedSoulMonsterBonus')
    monster=cond(1,22,(2,4095,0),yes=monster_bonus)
    condensed=tree.chain([tree.node(1,1,((2,'X2'),(1,'X1'),0),'Archer_CondensedSoulBase'),monster])
    sh,sr,se=read_table(source/'spell.txt')
    for row in sr:
        if len(row)<len(sh):continue
        ident=row[sh.index('SpellCommonAttribute.ID')]
        if ident=='2051':values={'OnLearn':str(learn),'OnEquip':str(equip[int(row[sh.index('SpellCommonAttribute.RuneSlotID')])]),'OnUnEquip':str(cleanup)}
        elif ident in ('20511','20512','20513','20514'):values={'BeforeEffect':str(condensed if ident=='20513' else damage)}
        else:continue
        for key,val in values.items():row[sh.index('SpellCommonAttribute.'+key)]=val
    ah,ar,ae=read_table(source/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>ah.index('TemplateID')}
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    upper=tree.node(0,1,(7,(2,'X2'),0),'Archer_HunterMaxAttack')
    for ident in range(20510,20520):
        assert str(ident) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(ident)].items() if k in row and v!=''})
        row.update(TemplateID=str(ident),Group=str(ident),Category='1',TimeCover='0',StackResetTime='1',
          StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='1' if ident<20518 else '3',StackSameTypeDiffCaster='3',
          InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='1')
        if ident==20518:row['OnAppendID']=str(upper)
        if ident==20519:row.update(HiddenToSelf='1',HiddenToClient='1',OnAppendID=str(timer),OnTimeupID=str(regen))
        ar.append([row[k] for k in ah])
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);tree.write(out/'modifier_tree.mdf')
    (out/'spell_var.txt').write_bytes((source/'spell_var.txt').read_bytes())
    manifest={'staged_only':True,'nodes':tree.added,'basis':'Actual WS individual soul aura IDs20510..17 retained; four souls, rune3 three. Idle timer uses existing rankX3/rune1X4 and resets on designated hits. Hunter X2 changes upper native archery attack. Bonus damage uses existing child X2 flat/X1 coefficient, Condensed Soul adds the C#25% monster coefficient. Passive slot4 follows native auto-equip and cleanup.',
      'reconstructed_balance':'Clear Mind25% extra soul chance is explicit reconstruction because current client has no probability variable.',
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')}}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'output':str(out),'nodes':len(tree.added)}))
if __name__=='__main__':main()
