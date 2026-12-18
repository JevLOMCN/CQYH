"""Restore missing Warrior switch/hidden-body chains; preserve existing ones."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table

def main():
    setting=ROOT/'setting'
    out=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\warrior-attacks-candidate');out.mkdir(exist_ok=True)
    tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Warrior_Attacks')
    roots={1042:(1435,10420),1043:(1436,10430),1049:(1437,10490),1050:(1450,10500),1051:(1451,10510)}
    bodies={body:(root,mark) for root,(body,mark) in roots.items()}
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h):continue
        raw=row[h.index('SpellCommonAttribute.ID')]
        if not raw.isdigit():continue
        sid=int(raw);rune=int(row[h.index('SpellCommonAttribute.RuneSlotID')] or 0);values={}
        if sid in roots:
            assert row[h.index('SpellCommonAttribute.OnCast')]=='0'
            values={'NextSpell':roots[sid][0],'OnCast':node(0,268,(sid,0,0))}
        elif sid in bodies:
            root,mark=bodies[sid]
            assert row[h.index('SpellCommonAttribute.OnExCast1')]=='0'
            flat,coef=(0,(1,'X1'))
            if sid==1450:flat,coef=(1,'X1'),(2,'X2')
            if sid==1451:flat,coef=3,10000
            values={'CasterCheckNode':node(0,268,(root,2,0)),
                'OnPrepare':node(0,268,(root,3,0)),
                'OnExCast1':103,'ExCastTime1':250 if sid!=1450 else 350,
                'BeforeEffect':node(1,1,(flat,coef,0)),
                'HardTime':1000,'HardTimeAffectedByCharLevel':0}
            if sid==1450:
                # Native collision-aware dash: do not invent a teleport or
                # bypass occupied tiles. Damage resolves after movement.
                values['OnCast']=node(0,8,(3,125,0))
            if sid in (1435,1450):values['BeforeEffect']=node(1,141,(sid,0,0))
            if sid==1437:
                missile=10491 if rune==1 else 10493 if rune==3 else 10490
                if rune!=2:values['OnExCast1']=tree.chain([node(0,70),node(0,6),node(0,7,(missile,0,1))])
                values['AfterEffect']=node(1,4,(10491,0,7000 if rune in (1,2) else 5000))
        elif sid in (10490,10491,10493):
            values={'OnCast':103,'BeforeEffect':node(1,1,((3,'X3'),(2,'X2'),0)),
                'AfterEffect':node(1,4,(10491,0,7000 if sid==10491 else 5000)),
                'HardTime':0,'TrigEvent':0,'LockType':3,'WeaponTypeR':3}
        elif sid==11350:
            values={'OnCast':103,'BeforeEffect':node(1,1,((1,'X1'),(2,'X2'),0)),
                'HardTime':0,'TrigEvent':0,'WeaponTypeR':3}
        for key,value in values.items():row[h.index('SpellCommonAttribute.'+key)]=str(value)
        if values:changes.append((sid,row[h.index('SpellCommonAttribute.RuneSlotID')],values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in [mark for _,mark in roots.values()]+[10491,11320,11321,11350]:
        assert str(sid) not in existing
        src=client[str(sid)];r={k:src.get(k,'0') or '0' for k in h}
        r.update(TemplateID=str(sid),Group=str(sid),Category='1',Interval='0',Delay='0',OnAppendID='0',OnRemoveID='0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        if sid==10491:
            r.update(Category='2',Type='0',Duration='5000',OnAppendID=str(tree.chain([node(0,1,(18,(4,'X4'),0)),node(0,1,(19,(4,'X4'),0))])))
        elif sid==11320:r['OnAppendID']=str(node(0,1,(20,(1,'X1'),0)))
        elif sid==11350:r['OnAppendID']=str(tree.chain([node(0,2,(18,(4,'X4'),0)),node(0,2,(19,(4,'X4'),0))]))
        rs.append([r[k] for k in h])
    write_table(out/'aura.txt',h,rs,e)
    h,rs,e=read_table(setting/'missile.txt')
    for row in rs:
        if len(row)>=len(h) and row[h.index('ID')] in ('10490','10491','10493'):
            sid=int(row[h.index('ID')]);row[h.index('OnTimeupID')]=str(node(2,1,(sid,0,0)))
    write_table(out/'missile.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    h,rs,e=read_table(setting/'spell_var.txt')
    for row in rs:
        if len(row)<len(h):continue
        d=dict(zip(h,row));sid=d.get('ID');rune=int(d.get('RuneSlotID') or 0) if d.get('RuneSlotID','').isdigit() else 0
        if sid not in ('1437','10490','10491','10493'):continue
        assert not any(d.get('Variable'+str(i))=='X4' for i in range(1,13))
        slot=next(i for i in range(1,13) if not d.get('Variable'+str(i)))
        row[h.index('Variable'+str(slot))]='X4';row[h.index('Value'+str(slot))]=str(250 if sid=='10491' or (sid=='1437' and rune==1) else 188)
    write_table(out/'spell_var.txt',h,rs,e)
    (out/'manifest.json').write_text(json.dumps({'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','missile.txt','modifier_tree.mdf')},'nodes':tree.added,'changes':changes,'basis':'Restore empty1042/43/49/1050/51 switch preparation and learned hidden bodies1435/36/37/1450/51. Actual WS aura indices and duration retained. Consume one-shot state at prepare; basic moon persistent. Native costs/CD/range/vars retained, except unusedX4 explicitly assigned private slow snapshot. Root/current rank-rune resolves through SwitchSpell. Core damage uses native coefficients rather than C# damage rebalance; basic moon flat3+1x explicitly reconstructed. Heavenly uses native collision-aware3-grid dash, not obstacle-bypassing teleport. Thunder actual10490/91/93fields native6s/delay/interval and child flatX3+coefX2 restored, no recursive events. Base/rushing3frame5s slow, Marsh4frame7s explicitly reconstructed stronger slow, Startling3frame7s and nofield per WSdescription. Heavenly shield bonus uses nativeX3flat with X4/rune1-2sidecarX5coef; rune1magic/rune2physical shield whitelists and nativeX4probability. Blazing distanceX1/X2/X3 and CollapseX3percent privateX4flag enlarge3lines once perprepare, no shared-template mutation. Enhanced1132 nativeX1accuracy/X2next-strikeflat/3s state and X3eventCD, enhanced1135 actual11350extra hit and6s X4speed after successfulpush/X3eventCD explicitly reconstructed from WS/native vars; C#enhanced templates missing. Existing1033/34/36/38 graphs untouched. GUI=false.'},indent=2),encoding='utf8')
    print(out)
if __name__=='__main__':main()
