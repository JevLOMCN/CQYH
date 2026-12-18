"""Stage owned Hunt marks/counters and the actual four/five-hit finisher."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
OWNERS=(15480,15400,15442,15430);TARGETS=(15487,15438,15448,15436);COUNTERS=(15486,15404,15447,15435)
STEPS=((15481,15482,15483,15484),(15401,15402,15403),(15443,15444,15445,15446),(15431,15432,15433,15434))

def main():
    out=BASE/'rogue-hunt-candidate';out.mkdir(exist_ok=True);setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0)):
        return tree.node(kind,key,params,'Rogue_Hunt')
    before=node(1,141,(1548,0,0));after=node(1,141,(1548,1,0))
    owner_append={};roots={}
    for rune,aid in enumerate(OWNERS):
        owner_append[aid]=tree.chain([node(0,14,(8,before,0)),node(0,14,(10,after,0))])
        roots[rune]=tree.chain([*[node(0,60,(other,0,0)) for other in (*OWNERS,*COUNTERS)],node(0,69,(aid,0,10100)),node(0,9,(TARGETS[rune],0,10100))])
    sh,sr,se=read_table(setting/'spell.txt')
    for row in sr:
        if len(row)<len(sh):continue
        sid=row[sh.index('SpellCommonAttribute.ID')];rune=row[sh.index('SpellCommonAttribute.RuneSlotID')];values={}
        if sid=='1548':values={'OnCast':str(roots[int(rune)]),'LockType':'1','RangeType':'0','MaxGrids':'8','MaxDistance':'1024','TargetObjectType':'3','TargetRelationship':'4','MaxTargetCount':'1','IgnoreClientTarget':'0'}
        if sid=='1542' and rune=='4':values={'AttackType':'4','JudgeType':'1'}
        if sid in ('15480','15481','15482','15483'):values={'OnCast':'0','OnExCast1':'0','BeforeEffect':'0','AfterEffect':'0','TrigEvent':'0','SelfCoolDown':'0','GroupCoolDown':'','InitialCostValue':'0','InitialCostValuePct':'0','CasterCCLimitBits':'0','LockType':'1'}
        for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in (*OWNERS,*TARGETS,*COUNTERS,*[x for group in STEPS for x in group]):
        assert str(sid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group=str(sid),Category='1' if sid in (*OWNERS,*COUNTERS) else '2',Type='0',TimeCover='0',Duration='10100',
            StackResetTime='1',StackSameIdSameCaster='2' if sid in COUNTERS else '1',StackSameIdDiffCaster='3',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='5' if sid in COUNTERS else '1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',Interval='0',OnAppendID=str(owner_append.get(sid,0)),OnRemoveID='0',OnTimeupID='0')
        ar.append([row[k] for k in ah])
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','missile.txt'):shutil.copy2(setting/name,out/name)
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')},'nodes':tree.added,
        'basis':'Reference owner/target/counter/step IDs for all4runes,8-grid object target,10100ms window. Eligible normal/dart/Critical/Flame/FireScythe/Calamity attacks only. Fivehits, EvilWords fourhits. Target marks and removal require exact caster ownership; different Assassins coexist. Existing nativeX1 outgoing bonus andX2 flat; finisherX3 flat andX4 percent interpreted as400%=4x/500%=5x. Hidden15480..83 retained for final visual notification without recursive gameplay effects.',
        'reconstruction':'Inscribed finisher reduces own and actual declared group cooldowns by5000ms: no recovered reduction quantity exists in the current reference. Extra rune stat/speed bonuses and target-death cleanup remain for subsequent stages.',
        'smoke_correction':'Root1542r4 now has physical4/judgment1; AttackType0 had prevented the configured explosion damage.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
