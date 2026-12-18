"""Stage all four real Shadow Guard templates and owner-side damage sharing."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')

def main():
    out=BASE/'rogue-guard-candidate';out.mkdir(exist_ok=True)
    setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    summon=tree.node(0,269,name='Rogue_ShadowGuard')
    share=tree.node(1,142,name='Rogue_ShadowGuardShare')
    append=tree.node(0,14,(9,share,0),'Rogue_ShadowGuardRegister')
    sh,sr,se=read_table(setting/'spell.txt')
    for row in sr:
        if len(row)>=len(sh) and row[sh.index('SpellCommonAttribute.ID')]=='1546':
            for key,value in {'OnCast':str(summon),'IgnoreClientTarget':'1','LockType':'3'}.items():row[sh.index('SpellCommonAttribute.'+key)]=value
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    def client_table(name,key):
        text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config',name).read_bytes(),ks)
        return {r[key]:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    ac=client_table('aura.txt','TemplateID');nc=client_table('npc.txt','TemplateID')
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    for aid in (15460,15461,15462,15463,15464,15468):
        assert str(aid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in ac[str(aid)].items() if k in row and v!=''})
        row.update(TemplateID=str(aid),Group=str(aid),Category='1',Type='0',TimeCover='0',Duration='15000',
            StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='0',Interval='0',OnAppendID=str(append) if 15460<=aid<=15463 else '0',OnRemoveID='0',OnTimeupID='0')
        ar.append([row[k] for k in ah])
    nh,nr,ne=read_table(setting/'npc.txt');aih,air,aie=read_table(setting/'new_ai.txt')
    native=next(dict(zip(nh,r)) for r in nr if len(r)>=len(nh) and r[nh.index('TemplateID')]=='2486')
    ai=next(dict(zip(aih,r)) for r in air if len(r)>=len(aih) and r[aih.index('AIID')]=='2486')
    for sid in (2491,2492,2494,2493):
        assert not any(len(r)>=len(nh) and r[nh.index('TemplateID')]==str(sid) for r in nr)
        assert not any(len(r)>=len(aih) and r[aih.index('AIID')]==str(sid) for r in air)
        row=dict(native)
        for key in ('Index','BodyType','NameID','DisplayName','ActorType','NPCIcon','Radius','RadiusScale'):
            if key in row and nc[str(sid)].get(key):row[key]=nc[str(sid)][key]
        row.update(TemplateID=str(sid),ClientTemplateID=str(sid),AIData=str(sid),AIDataID=str(sid),AttackRange='0',CanbeThrown='1',NeverBeHit='0',Invincible='0')
        nr.append([row.get(k,'0') for k in nh])
        row=dict(ai);row.update(AIID=str(sid),AIDescription='Stationary shadow guard; owned lifecycle in rogue_guard.cpp',CanRun='0',WalkSpeed='0',RunSpeed='0',LiveTime='0',DisappearOnTimeout='0')
        air.append([row.get(k,'0') for k in aih])
    for name,h,rs,e in [('spell.txt',sh,sr,se),('aura.txt',ah,ar,ae),('npc.txt',nh,nr,ne),('new_ai.txt',aih,air,aie)]:write_table(out/name,h,rs,e)
    tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','missile.txt'):shutil.copy2(setting/name,out/name)
    names=('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt','npc.txt','new_ai.txt')
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in names},'nodes':tree.added,
        'basis':'Exact WS2491/2492/2494/2493 ActorType5 visual templates; native dedicated idle AI shell reused without follow/attack scheduling. C#HP100+ownerMaxHP25/30/35/40%, Iron30/35/40/50%. Reference share base10/10/20/30%, Mourning20%, Iron/Dark10%. Native rankX1 seconds used for ordinary lifetime, DarkX1 effective distance5/6/7/8 withX2 lifetime9/11/13/15seconds. Range4 otherwise. Actual damage transfer limited by live guard HP; no global pet slots or drop rewards. Owner map/death/logout, NPCdeath/destruction and natural expiry remove both registry and owner buffs.',
        'reconstruction':'Generic spell damage protection10% is explicit reconstruction: shipped description promises protection but no coefficient exists in reference15468. Native neutral NPC pattern9750 reused for non-HP base attributes; exact complete guard combat statistics are not claimed recovered.',
        'known_reference_conflict':'Mourning reference20% is below base rank3 reference30% despite its description saying increase; preserve reference coefficients and record this balance conflict rather than silently inventing a new rate.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
