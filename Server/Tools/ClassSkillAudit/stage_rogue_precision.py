"""Separate Precision probabilities from flat damage; activate owned1933 chain."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
from stage_monster_families import stage
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-precision-candidate';out.mkdir(exist_ok=True)
    families=stage(out);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Rogue_Precision');tree.link(n,yes=yes,no=no);return n
    trigger=node(1,141,(1534,0,0));equip={}
    for rune in range(6):
        parts=[node(0,1,(20,(1,'X1'),0))]
        if rune in (0,1,2,3):
            flat=node(1,8,(0,(2,'X2'),0));monster=node(1,143,(0,1,0),yes=flat)
            basic=node(1,36,(1530,65535,0),yes=monster);parts.append(node(0,17,(8,basic,0)))
        if rune==2:parts.extend([node(0,1,(12,(3,'X3'),0)),node(0,1,(13,(4,'X4'),0))])
        if rune in (4,5):parts.append(node(0,17,(10,trigger,0)))
        equip[rune]=tree.chain(parts)
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h):continue
        sid=row[h.index('SpellCommonAttribute.ID')];rune=int(row[h.index('SpellCommonAttribute.RuneSlotID')]) if row[h.index('SpellCommonAttribute.RuneSlotID')].isdigit() else -1
        if sid=='1534':values={'OnEquip':str(equip[rune]),'NextSpell':'1933'}
        elif sid=='1933':
            ready=15345 if rune==5 else 15342
            damage=node(1,1,((3,'X3') if rune==5 else 0,(2,'X2') if rune==5 else (3,'X3'),0))
            values={'CasterCheckNode':str(node(0,67,(ready,ready,1))),'OnCast':str(node(0,60,(ready,0,0))),'BeforeEffect':str(damage),
                'OnPrepare':'0','SwitchSpell':'1534','CanEquip':'0','CastType':'1','NeedCache':'1','AttackType':'4','JudgeType':'1','TrigEvent':'0',
                'LockType':'1','RangeType':'7','RangeParam1':'3','RangeParam2':'0','MaxTargetCount':'9','TargetObjectType':'3','TargetRelationship':'4',
                'InitialCostValue':'0','SelfCoolDown':'0','GroupCoolDown':'','MaxGrids':'1','MaxDistance':'128','PrepareTimeMin':'0','HardTime':'1450',
                'IgnoreDefense':'0','HardTimeAffectedByCharLevel':'0'}
            for i,ms in enumerate((400,600) if rune==5 else (400,600,850,1100,1350),1):
                values['ExCastTime'+str(i)]=str(ms);values['OnExCast'+str(i)]='103'
            if rune==5:
                for i in (3,4,5):values['ExCastTime'+str(i)]='0';values['OnExCast'+str(i)]='0'
        else:continue
        for key,value in values.items():row[h.index('SpellCommonAttribute.'+key)]=value
        changes.append((sid,rune,values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in (15341,15342,15344,15345,15346):
        assert str(sid) not in existing
        row={k:'0' for k in h};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group=str(sid),Category='1',Type='0',Duration='10000' if sid==15341 else '1000' if sid==15344 else '6000',
            StackSameIdSameCaster='2' if sid==15341 else '1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='5' if sid==15341 else '1',StackResetTime='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',
            OnAppendID='0',OnRemoveID='0',OnTimeupID='0',Interval='0')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','missile.txt','npc.txt'):shutil.copy2(setting/name,out/name)
    names=('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt','npc.txt','class_skill_monsters.txt')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in names},'changes':changes,'nodes':tree.added,'monster_families':families,
        'basis':'Rogue Precision rune4/5 nativeX2 is a probability, never flat damage. Normal successful attack uses learned current rune, natural probability. BloodShadow5stacks10s →15342ready6s+rankSeconds; actual1933 SwitchSpell1534 consumes once. Five reference times400/600/850/1100/1350ms; Flash1933rune5 two actualWS-compatible hits400/600ms using nativeX2 coefficient/X3flat. PrecisionJudgment ordinary wildNPC physical必中; CriticalHawkEye ordinary/bossX3/X4 and HuntingWoma/ZumaX3 chance use exact target classification.',
        'reconstruction':'BloodShadow five reference per-hit coefficients and second-hit-onward ignoreDefense use only its private cast instance, not shared template. Flash uses nativeX2/X4 first/second coefficient and nativeX3flat. Missing reference family2/3/6 is explicitly recorded; no name-based inference. GUI effects not verified.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
