"""Restore target-bound Dart, delayed slow, bounded recall and one-hop spread."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
RECALL_PROFILE={'CastType':'1','CanEquip':'0','SwitchSpell':'1541','NeedCache':'1','WeaponTypeR':'3',
    'AttackType':'0','JudgeType':'0','LockType':'1','RangeType':'0','MaxGrids':'8','MaxDistance':'1024',
    'TargetObjectType':'3','TargetRelationship':'4','TargetStance':'7','SelfStance':'7','IgnoreClientTarget':'0',
    'SelfCoolDown':'0','GroupCoolDown':'','InitialCostValue':'0','InitialCostValuePct':'0',
    'PrepareType':'2','PrepareTimeMin':'0','PrepareTimeMax':'0','HardTime':'125','DuraCost':'0',
    'BeforeEffect':'0','AfterEffect':'0','OnExCast1':'0','OnExCast2':'0','OnExCast3':'0','OnExCast4':'0','OnExCast5':'0'}
def main():
    out=BASE/'rogue-dart-candidate';out.mkdir(exist_ok=True);setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    cast=tree.node(0,268,(1541,0,0),'Rogue_DartRecall')
    landed=tree.node(1,141,(1541,0,0),'Rogue_DartLanded')
    expired=tree.node(0,268,(1541,1,0),'Rogue_DartDelayExpiry')
    slow=tree.node(0,1,(19,(4,'X4'),0),'Rogue_DartRankRunSlow')
    damage=tree.node(1,1,((3,'X3'),(2,'X2'),0),'Rogue_DartNativeDamage')
    mark=tree.node(0,67,(15412,15412,1),'Rogue_PursuitMark')
    check=tree.node(0,226,(1541,1,0),'Rogue_PursuitRune');tree.link(check,yes=mark)
    sh,sr,se=read_table(setting/'spell.txt')
    for row in sr:
        if len(row)<len(sh):continue
        sid=row[sh.index('SpellCommonAttribute.ID')]
        if sid=='1541':values={'OnCast':str(cast),'OnExCast1':'101','BeforeEffect':str(damage),'AfterEffect':str(landed),'NextSpell':'1934',
                'LockType':'1','RangeType':'0','TargetObjectType':'3','TargetRelationship':'4','MaxDistance':'1024','MaxGrids':'8','AttackType':'4','JudgeType':'1','IgnoreClientTarget':'0'}
        elif sid=='1934':values=dict(RECALL_PROFILE,OnCast=str(cast),CasterCheckNode=str(check))
        else:continue
        for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in (15410,15411,15412,15413,15414):
        assert str(sid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group=str(sid),Category='1' if sid==15412 else '2',Type='0',TimeCover='0',
            Duration='6000' if sid==15411 else '5000' if sid==15413 else '4000',
            StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='3',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',Interval='0',OnAppendID=str(slow) if sid==15411 else '0',
            OnRemoveID=str(expired) if sid in (15410,15413,15414) else '0',OnTimeupID='0',
            TrigOnRemoveWhenTimeup='1' if sid in (15410,15413,15414) else '0',TrigOnRemoveWhenDispel='0')
        ar.append([row[k] for k in ah])
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','missile.txt'):shutil.copy2(setting/name,out/name)
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')},'nodes':tree.added,
        'basis':'WS/client has no distinct Dart missile template (all actual client missile rows inspected), so use real object-target1541 notification and original ExCast1 damage, not a borrowed arrow asset. Existing nativeX2 damage coefficient/X3 flat andX4 run-slow frame curve retained; delay4000ms, slow6000ms reference. Recall owner15412 lasts4000ms and stores exact hit target; private instance flag30 is absent from all live Char138/Bullet64 flags. Same1541 ID/serial, no extra MP, no new damage, no resetting or overwriting the original throw self/group CD. Existing busy/alive/PK/scene/range/landing rules stay native.',
        'spread':'Reference15414 first delay4s; one native3x3 scan around the target applies15413 to at most8legal enemies, then its5s reference delay applies slow and does not spread again. No second direct damage is fabricated for the reference empty propagation effect.',
        'interpretation':'Existing nativeX3/X4 are bound as flat damage and run-slow frames; C# damage/rank curve differs. Native target-bound cast notification is verified separately from actual GUI dart trail, which remains gui_verified=false.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
