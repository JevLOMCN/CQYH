"""Finish actual shipped Crit/Flame/Scythe children, fields and inscriptions."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-combo-extras-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Rogue_ComboExtra');tree.link(n,yes=yes,no=no);return n
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    def client(name,key):
        t,_,_=crypto.source_text((Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config')/name).read_bytes(),ks)
        return {r[key]:r for r in csv.DictReader(io.StringIO(t),delimiter='\t')}
    cs=client('spell.txt','SpellCommonAttribute.ID');ca=client('aura.txt','TemplateID')
    # Actual WS19311 and19321 exist; never assign a borrowed child or missile.
    assert all(str(i) in cs for i in (19311,19321))
    listener=node(0,17,(10,node(1,141),0))
    back_effect=tree.chain([node(1,8,(0,(3,'X3'),0)),node(1,6,(15311,1,1500))])
    back=node(1,36,(1930,65535,0),yes=node(1,23,(2,0,0),yes=back_effect))
    crit_back=tree.chain([listener,node(0,17,(8,back,0))])
    blood=tree.chain([node(1,8,(0,(3,'X3'),0)),node(1,6,(15340,1,1000))])
    chance=node(1,2,((4,'X4'),0,0),yes=blood)
    damage=tree.chain([node(1,8,(0,(2,'X2'),0)),node(1,102,(6,0,0),no=chance)])
    npc=node(1,143,(0,1,0),yes=damage)
    precise=tree.chain([node(0,1,(20,(1,'X1'),0)),node(0,17,(8,node(1,36,(1530,65535,0),yes=npc),0))])
    sh,sr,se=read_table(setting/'spell.txt');changes=[]
    def update(row,values):
        for k,v in values.items():row[sh.index('SpellCommonAttribute.'+k)]=str(v)
    burst=node(1,1,(0,(3,'X3'),0))
    for row in sr:
        if len(row)<len(sh):continue
        sid=row[sh.index('SpellCommonAttribute.ID')];rune=row[sh.index('SpellCommonAttribute.RuneSlotID')];values={}
        if sid=='1531' and rune=='2':values={'OnEquip':crit_back}
        elif sid=='1534' and rune=='1':values={'OnEquip':precise}
        elif sid in ('15311','15312'):
            values={'AttackType':4,'JudgeType':1,'CastType':2,'CanEquip':0,'TrigEvent':0,'OnCast':103,'BeforeEffect':burst,'AfterEffect':0,'OnExCast1':0,
                'IgnoreDefense':1 if sid=='15312' else 0,'LockType':1,'RangeType':7,'RangeParam1':3,'MaxTargetCount':9,'TargetObjectType':2,'TargetRelationship':4,'TargetDeadLimit':1,'MaxGrids':8,'MaxDistance':1024,
                'InitialCostValue':0,'InitialCostValuePct':0,'SelfCoolDown':0,'GroupCoolDown':'','CasterCCLimitBits':0}
        elif sid=='1931' and rune=='2':values={'OnCast':tree.chain([node(0,60,(15350,0,0)),node(0,7,(15351,0,0))])}
        elif sid=='1931' and rune=='3':values={'AfterEffect':node(1,4,(15353,0,6000))}
        elif sid=='1932' and rune=='2':values={'OnCast':tree.chain([*[node(0,60,(i,0,0)) for i in (15390,15380,15382,15383,15384,15385)],node(0,7,(15390,0,0))])}
        if values:update(row,values);changes.append((sid,rune,values))
    existing={r[sh.index('SpellCommonAttribute.ID')] for r in sr if len(r)>=len(sh)}
    for sid in (19311,19321):
        row=next((r for r in sr if len(r)>=len(sh) and r[sh.index('SpellCommonAttribute.ID')]==str(sid) and r[sh.index('SpellCommonAttribute.RuneSlotID')]=='0'),None)
        if row is None:row=[cs[str(sid)].get(k,'0') or '0' for k in sh];sr.append(row)
        values={'ID':sid,'RuneSlotID':0,'SwitchSpell':0,'CanEquip':0,'CastType':2,'AttackType':4,'JudgeType':1,'TrigEvent':0,
            'OnCast':103,'OnPrepare':0,'BeforeEffect':node(1,1,((4,'X4') if sid==19311 else 0,(3,'X3'),0)),'AfterEffect':0,'CasterCheckNode':0,'TargetCheckNode':0,
            'LockType':3,'RangeType':7 if sid==19311 else 13,'RangeParam1':3,'RangeParam2':0 if sid==19311 else 5,'MaxTargetCount':9 if sid==19311 else 20,
            'TargetObjectType':3,'TargetRelationship':4,'TargetDeadLimit':0,'SelfCoolDown':0,'GroupCoolDown':'','InitialCostValue':0,'InitialCostValuePct':0,
            'PrepareTimeMin':0,'PrepareTimeMax':0,'HardTime':0,'CasterCCLimitBits':0,'MaxGrids':8,'MaxDistance':1024,'IgnoreClientTarget':0,'NextSpell':0}
        if sid==19321:values['IgnoreDefense']=1
        for i in range(1,6):values['OnExCast'+str(i)]=0;values['ExCastTime'+str(i)]=0
        update(row,values);changes.append((sid,0,values))
    write_table(out/'spell.txt',sh,sr,se)
    vh,vr,ve=read_table(setting/'spell_var.txt')
    t,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\spell_var.txt').read_bytes(),ks)
    cv=list(csv.DictReader(io.StringIO(t),delimiter='\t'))
    vr=[r for r in vr if not (len(r)>=len(vh) and r[vh.index('ID')] in ('19311','19321') and r[vh.index('RuneSlotID')]=='0')]
    for row in vr:
        if len(row)>=len(vh) and row[vh.index('ID')]=='1534' and row[vh.index('RuneSlotID')]=='1' and row[vh.index('Level')].isdigit():
            assert 'X3' not in row;i=next(i for i in range(1,13) if not row[vh.index('Variable'+str(i))]);row[vh.index('Variable'+str(i))]='X3';row[vh.index('Value'+str(i))]=str(15+5*int(row[vh.index('Level')]))
    for sid in (19311,19321):
        source=[r for r in cv if r.get('ID')==str(sid) and r.get('RuneSlotID')=='0' and r.get('Level','').isdigit()]
        assert {r['Level'] for r in source}=={'0','1','2','3'},(sid,'missing WS ranks')
        for src in source:
            row={k:src.get(k,'') for k in vh}
            for i in range(1,13):
                key=row.get('Variable'+str(i),'')
                if key=='X5' and sid==19311:row['Variable'+str(i)]='X4'
                elif key.startswith('X') and key not in ('X1','X2','X3','X4'):row['Variable'+str(i)]='';row['Value'+str(i)]=''
            vr.append([row[k] for k in vh])
    write_table(out/'spell_var.txt',vh,vr,ve)
    mh,mr,me=read_table(setting/'missile.txt')
    for row in mr:
        if len(row)<len(mh):continue
        sid=row[mh.index('ID')]
        if sid not in ('15351','15390'):continue
        for key,value in {'OnCreateID':0,'OnCollisionID':0,'OnTimeupID':node(2,1,(19311 if sid=='15351' else 19321,0,0)),
            'Delay':750 if sid=='15351' else 1000,'Interval':3000 if sid=='15351' else 1000,'LifeTime':3000}.items():row[mh.index(key)]=str(value)
    write_table(out/'missile.txt',mh,mr,me)
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    for sid in (15311,15312,15340,15353):
        assert str(sid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in ca[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group=str(sid),Category='2' if sid==15353 else '1',Type='0',Duration='6000' if sid==15353 else '1000' if sid==15340 else '10000',
            StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',InitStackCount='1',MaxStackCount='1',StackResetTime='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',OnAppendID='0',OnRemoveID='0',OnTimeupID='0',Interval='0')
        if sid==15353:row.update(Interval='2000',Delay='1000',OnTimeupID=str(node(0,63)),EffectValueX='3',EffectPctX='0',EffectValue='0',EffectPct='0',IgnoreDefense='1',AttackType='4')
        if sid==15311:row['Duration']='1500'
        ar.append([row[k] for k in ah])
    write_table(out/'aura.txt',ah,ar,ae);tree.write(out/'modifier_tree.mdf')
    names=('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in names},'changes':changes,'nodes':tree.added,
        'basis':'Actual shipped15311/12 Slaughter burst children, coefficientX3; deadNPC accepted solely as area center, other legalNPCs scanned. Critical kills15312 ignores defense. Backstab uses native Bullet23 behind predicate and parentX3flat. PrecisionJudgment ordinaryNPC X4chance adds reference15/20/25/30flat with15340cue. Actual WS19311/19321 children are imported with exact rank data;19311unsupportedX5flat moves to unusedX4, avoiding unsupported native fifth parameter. SkyDragon real15351visual delayed750ms damage,3s lifetime; FireDance real15390 fields1s pulses3s, each real placed grid independently damages current occupants. Scorch15353 real11rank3 dot1s/3s/5s,6s life. FireScythe true1932 killing blow refreshes actual declared CDs once per nativeX4eventCD.',
        'reconstruction':'Current source has no potion magnitude for Hunting/Scorch despite WS descriptions. Hunting15312 lasts reference10s and boosts slow HP/MP potion ticks50%; Scorch halves slow HP potion ticks. Applies only known states to actual native drug recovery, leaves instant potions, spell/natural recovery and unaffected actors unchanged. Explicit balance reconstruction, not recovered official multipliers. Missile/child GUI assets not visually verified.'}
    manifest['basis']=manifest['basis'].replace('each real placed grid independently damages current occupants','one native directional3x5 field damages current occupants')
    manifest['fire_area_correction']='Actual Char7 creates one field.19321uses native15390 directional3x5 and true-damage defense bypass, retains WSX3 coefficient rather than C# flat35.'
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
