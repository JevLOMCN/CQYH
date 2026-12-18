"""Restore real smoke fields, owner/allied buffs and enemy inscription effects."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')

def main():
    out=BASE/'rogue-smoke-candidate';out.mkdir(exist_ok=True)
    setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Rogue_Smoke');tree.link(n,yes=yes,no=no);return n
    child={15420:tree.chain([node(0,70,(1,0,0)),node(0,10,(15420,0,2500))]),
           15421:tree.chain([node(0,70,(1,0,0)),node(0,10,(15422,0,2500))]),
           15423:tree.chain([node(0,70,(1,0,0)),node(0,10,(15426,0,2500))])}
    def avoid():
        dodge=node(1,2,((2,'X2'),0,0),yes=node(1,45,(2,0,0)))
        return node(0,14,(3,node(1,116,(2,4095,0),yes=dodge),0))
    owner=tree.chain([avoid(),node(0,14,(8,node(1,22,(2,4095,0),yes=node(1,8,(0,(3,'X3'),0))),0))])
    # ModifierChar_A takes milliseconds, not reference frame counts.
    ally=avoid();slow=tree.chain([node(0,1,(18,188,0)),node(0,1,(19,188,0))])
    sh,sr,se=read_table(setting/'spell.txt');changes=[]
    for row in sr:
        if len(row)<len(sh):continue
        sid=row[sh.index('SpellCommonAttribute.ID')];values={}
        if sid=='1542':
            rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')]);place=node(0,7,(15420+rune,0,0))
            cast=tree.chain([node(0,70),node(0,6),place]) if rune==4 else place
            values={'OnCast':str(cast),'LockType':'3','IgnoreClientTarget':'1','BeforeEffect':str(node(1,1,(20,0,0))) if rune==4 else '0','TargetObjectType':'3','TargetRelationship':'4','RangeType':'7','RangeParam1':'5','MaxTargetCount':'25'}
            if rune==4:values.update(AttackType='4',JudgeType='1')
        elif sid.isdigit() and int(sid) in (*child,15422):
            ident=int(sid);values={'OnCast':str(child[ident]) if ident in child else '103','OnExCast1':'0','TrigEvent':'0',
                'SelfCoolDown':'0','GroupCoolDown':'','InitialCostValue':'0','InitialCostValuePct':'0','CasterCCLimitBits':'0',
                'LockType':'3','RangeType':'7','RangeParam1':'5','RangeParam2':'0','MaxTargetCount':'25',
                'TargetRelationship':'1' if ident==15420 else '2' if ident==15421 else '4',
                'TargetObjectType':'1' if ident in (15420,15421,15423) else '2'}
            if ident==15422:values['BeforeEffect']=str(node(1,1,((3,'X3'),0,0)))
        if values:
            for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
            changes.append({'id':sid,'fields':values})
    mh,mr,me=read_table(setting/'missile.txt')
    for row in mr:
        if len(row)<len(mh) or row[mh.index('ID')] not in tuple(str(x) for x in range(15420,15425)):continue
        rune=int(row[mh.index('ID')])-15420
        parts=[node(2,1,(15420,0,0)),node(2,1,(15421,0,0))]
        if rune==1:parts.append(node(2,1,(15422,0,0)))
        if rune==3:parts.append(node(2,1,(15423,0,0)))
        tick=tree.chain(parts)
        for key,value in {'OnCreateID':str(tick),'OnTimeupID':str(tick),'OnCollisionID':'0','Delay':'0'}.items():row[mh.index(key)]=value
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid,append in ((15420,owner),(15422,ally),(15426,slow)):
        assert str(sid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group=str(sid),Category='2' if sid==15426 else '1',Type='0',TimeCover='0',Duration='2500',
            StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',Interval='0',OnAppendID=str(append),OnRemoveID='0',OnTimeupID='0')
        ar.append([row[k] for k in ah])
    for name,h,rs,e in [('spell.txt',sh,sr,se),('aura.txt',ah,ar,ae),('missile.txt',mh,mr,me)]:write_table(out/name,h,rs,e)
    tree.write(out/'modifier_tree.mdf');shutil.copy2(setting/'spell_var.txt',out/'spell_var.txt')
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')},'nodes':tree.added,'changes':changes,
        'basis':'Use real15420..24 WS10s smoke missiles and existing1s/2s intervals. Hidden15420self and15421native allies preserve their actualX2 monster-only dodge chance and selfX3 monster damage bonus. Separate enemy scans preserve attack-mode relationships. Suffocation uses existing hidden15422X3 flat damage only againstNPCs. Slow reference+3frames walk/run. Burst deals real root1542 damage once.',
        'reconstruction':'Smoke aura retention2500ms accommodates the native2s pulse interval. Burst flat20 is an explicit reconstruction because current WS rune4 has no damage variables. Reference smoke lasts10s+5s/rank, while actual native/WS missile table is10s fixed; preserved actual table pending complete lifetime parity.',
        'remaining':'Corrosion inscription armor bypass and exact end-to-end dodge/ally behavior still require subsequent acceptance; no full Smoke completion claim.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
