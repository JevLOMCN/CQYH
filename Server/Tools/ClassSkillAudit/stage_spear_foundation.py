"""Spear accuracy/tearing, utility push, real thrust and fighting-spirit modes."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'spear-foundation-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,args,'Spear_Foundation');tree.link(n,yes=yes,no=no);return n
    accurate=tree.chain([node(0,1,(20,(1,'X1'),0)),node(0,17,(8,node(1,141,(1201,0,0)),0))])
    hook=node(0,17,(10,node(1,141,(1205,0,0)),0))
    auto={sid:node(0,142,(slot,sid,0),no=node(0,192,(slot,0,0))) for sid,slot in ((1201,3),(1205,4))}
    zero=node(1,1)
    slow=node(1,2,((1,'X1'),0,0),yes=node(1,4,(12021,0,(2,'X2'))))
    stun=node(1,2,((1,'X1'),0,0),yes=node(1,22,(2,4095,0),yes=node(1,102,(6,0,0),no=node(1,4,(49160,0,3000)))))
    push={}
    for rune in range(3):
        effect=tree.chain([node(1,3,((4,'X4'),3,1))]+([slow] if rune==1 else [stun] if rune==2 else []))
        push[rune]=node(1,52,(0,0,0),yes=effect)
    h,rs,e=read_table(setting/'spell.txt');changed=[]
    for r in rs:
        if len(r)<len(h):continue
        sid=r[h.index('SpellCommonAttribute.ID')]
        if not sid.isdigit():continue
        rune=int(r[h.index('SpellCommonAttribute.RuneSlotID')]);values={}
        if sid=='1201':values={'OnLearn':auto[1201],'OnEquip':accurate}
        elif sid=='1205':values={'OnLearn':auto[1205],'OnEquip':hook}
        elif sid=='1202':values={'AttackType':1,'JudgeType':0,'LockType':4,'RangeType':7,'RangeParam1':3,'MaxTargetCount':3,'OnExCast1':103,'BeforeEffect':zero,'AfterEffect':push[rune]}
        elif sid in ('1204','1219'):
            distance=6 if sid=='1204' and rune==3 else 4
            values={'OnExCast1':tree.chain([node(0,8,(distance,125,0)),103]),'BeforeEffect':node(1,1,((1,'X1'),(2,'X2'),0)),
                'LockType':2,'RangeType':13,'RangeParam1':1,'RangeParam2':distance,'MaxTargetCount':8,'IgnoreClientTarget':1,'AttackType':1,'JudgeType':1,'HardTimeAffectedByCharLevel':0}
        elif sid=='1206':values={'OnCast':node(0,268,(1206,0,0)),'NextSpell':1606,'LockType':0,'TargetObjectType':1,'TargetRelationship':1}
        elif sid=='1606':values={'OnCast':node(0,268,(1606,0,0)),'SwitchSpell':1206,'NextSpell':0,'CanEquip':0,'LockType':0,'TargetObjectType':1,'TargetRelationship':1}
        for k,v in values.items():r[h.index('SpellCommonAttribute.'+k)]=str(v)
        if values:changed.append((sid,rune,values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'spell_var.txt')
    for r in rs:
        if len(r)>=len(h) and r[h.index('ID')]=='1202' and r[h.index('Level')].isdigit():
            assert 'X4' not in r;i=next(i for i in range(1,13) if not r[h.index('Variable'+str(i))])
            r[h.index('Variable'+str(i))]='X4';r[h.index('Value'+str(i))]=str(int(r[h.index('Level')])+1)
    write_table(out/'spell_var.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    defense=lambda variable: [node(0,1,(a,(variable,'X'+str(variable)),0)) for a in (2,3,4,5)]
    append={12021:tree.chain([node(0,1,(18,63,0)),node(0,1,(19,125,0))]),
        12060:tree.chain([node(0,1,(7,(1,'X1'),0)),*defense(3)]),
        12061:tree.chain([*defense(2),*defense(3)]),12063:node(0,1,(7,(1,'X1'),0)),12064:tree.chain(defense(2))}
    for sid in (12021,12050,12051,12052,12060,12061,12063,12064):
        assert str(sid) not in existing and str(sid) in client
        row={k:client[str(sid)].get(k,'0') or '0' for k in h}
        duration=7200000 if sid>=12060 else 5000 if sid in (12050,12051) else 1000 if sid==12052 else 2000
        row.update(TemplateID=str(sid),Group=str(sid),Category='2' if sid in (12021,12050,12051) else '1',Type='0',Duration=str(duration),Interval='0',Delay='0',OnAppendID=str(append.get(sid,0)),OnRemoveID='0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='5' if sid in (12050,12051) else '1',StackSameIdSameCaster='2' if sid in (12050,12051) else '1',StackSameIdDiffCaster='3' if sid in (12021,12050,12051) else '1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',StackResetTime='1')
        if sid in (12050,12051):row.update(OnTimeupID=str(node(0,63)),Interval='1000',Delay='1000',EffectValue='2' if sid==12050 else '4',EffectValueX='0',EffectPct='0',EffectPctX='0',IgnoreDefense='1',AttackType='1')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changed,
      'basis':'Intermediate spear auto-equips nativepassive3, nativeX1Accuracy; Hook auto-equips4, real naturalX1chance,2/4trueHPperstack/1s,max5,nativeX2duration5sor10s; sourceC#6s/9sdiffers. Wound variants migrate only own stacks and cap5. Rune4trueplayerfive-stack hit healsX3once/1s. Spearaccuracyrune1naturalX2instantkill only ordinarywildquality<6, notboss/pet/player; rune2privateNPCaccuracy bonusX1*10explicit reconstruction; rune3true nonbasic skill killing blow X3chance healsX2. Subdue1202is a push utility per bothWSdescription/C#:0damage,no physical dodge,strictly lower-level target,rank1/2/3/4grids3frames/grid; rune1nativeX1chance/X2duration slowwalk1/run2frames, rune2NPCparalysis3squality<6. Thrust nativeX1flatwas missing; now plusX2coefficient,directional1x4or1x6damage,real4/6gridDash2frames/gridvia normal collision checks. Consecutive charge counts and full Thrust extra runes still pending. Fury1206/Roaming1606real own modes/2hours,MainNextSpellcreates true nonpersistent1606, physicalmaxX1/defensesX2,DragonScalesnativeX3extra defense,DragonMightcompanions12063/64double effect matching C#companion structure with WSamounts. All costs/CD remain native. Bloodconversion on mode change, otheractive/support/summon/toggle/awakening/enhanced skills remain for following stages.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
