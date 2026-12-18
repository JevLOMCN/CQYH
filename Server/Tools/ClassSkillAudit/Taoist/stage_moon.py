"""Exact2481..2484 pet resource reconstruction, append-only native data."""
from pathlib import Path
import argparse,hashlib,json,sys
BASE=Path(__file__).resolve().parent
sys.path.insert(0,str(BASE.parent))
from catalog import ROOT
from native_config import Modifiers,read_table,write_table
REF=Path(r'D:/TLCY/天龙传永/游戏数据/Database/System/Npc数据/怪物数据')
def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,default=ROOT/'setting');p.add_argument('--output',type=Path,default=BASE/'candidate-moon');a=p.parse_args();a.output.mkdir(exist_ok=True)
    def src(n):return a.setting/n if (a.setting/n).is_file() else ROOT/'setting'/n
    def read(n):return read_table(src(n))
    tree=Modifiers(src('modifier_tree.mdf'));audit=json.loads((BASE/'audit/summons.json').read_text(encoding='utf-8'))
    clients={r['TemplateID']:r for r in audit['client_templates']};hashes={};skipped=[]
    h,rs,e=read('npc.txt');native={r[h.index('TemplateID')]:dict(zip(h,r)) for r in rs if len(r)>=len(h)}
    growth=['Rune\tLevel\tAttr\tBase\tSource\tRate'];levels=['零级','一级','二级','三级','四级','五级','六级','七级']
    for rune in range(4):
        ident=str(2481+rune);assert ident not in native
        ref=next(REF.glob(ident+'-*'));data=json.loads(ref.read_text(encoding='utf-8-sig'));hashes[str(ref)]=hashlib.sha256(ref.read_bytes()).hexdigest()
        assert str(data['怪物编号'])==ident and data['怪物名字']==clients[ident]['DisplayName']
        r=native['9291'].copy();r.update({k:v for k,v in clients[ident].items() if k in h})
        r.update(TemplateID=ident,NameID=data['怪物名字'],DisplayName=data['怪物名字'],AIData=ident,AIDataID=ident,Pattern=native['9291']['Pattern'],ClientTemplateID=ident,Level='40',Profit='0',ExpRate='0',SoulRate='0',DailyExp='0',SpellEffectGroups='0',NPCScriptName='0',ShopID='0',Invincible='0',NeverBeHit='0',AuraInvalid='0')
        rs.append([r[k] for k in h])
        bases={g['属性']:g for g in data.get('怪物成长',[])}
        inherit={g['转换属性']:g for g in data.get('继承属性',[])}
        for attr in sorted(set(bases)|set(inherit)):
            if attr in (18,36) or not 2<=attr<=52:
                skipped.append({'rune':rune,'attribute':attr,'reason':'foreign speed/attack-speed units or outside native statABI'});continue
            gain=inherit.get(attr,{});source=gain.get('继承属性',0);rate=round(gain.get('继承比例',0)*10000)
            assert 0<=source<=52
            for level in range(8):growth.append(f'{rune}\t{level}\t{attr}\t{bases.get(attr,{}).get(levels[level],0)}\t{source}\t{rate}')
    write_table(a.output/'npc.txt',h,rs,e)
    (a.output/'taoist_moon.txt').write_text('\r\n'.join(growth)+'\r\n',encoding='utf-8')
    h,rs,e=read('new_ai.txt');ais={r[h.index('AIID')]:dict(zip(h,r)) for r in rs if len(r)>=len(h)}
    for rune in range(4):
        ident=str(2481+rune);assert ident not in ais
        d=ais['9166'].copy()
        for k in h:
            if 'Spell' in k or k.startswith('InitAura'):d[k]='0'
        d.update(AIID=ident,AIDescription='Taoist Moon owner-assist only',ScanEnemyRange='0',ScanFriendRange='0',Follow='1',Patrol='0',LiveTime='0',DisappearOnTimeout='1')
        rs.append([d[k] for k in h])
    write_table(a.output/'new_ai.txt',h,rs,e)
    h,rs,e=read('pet.txt');existing={r[h.index('ID')] for r in rs if len(r)>=len(h)}
    for rune in range(4):
        assert str(10+rune) not in existing
        for level in range(8):
            d={k:'0' for k in h};d.update(ID=str(10+rune),AIID=str(2481+rune),BornType='petBornHoly',Level=str(level),HitRate='20')
            rs.append([d[k] for k in h])
    write_table(a.output/'pet.txt',h,rs,e)
    h,rs,e=read('spell.txt');pre='SpellCommonAttribute.';changes=[]
    for r in rs:
        if len(r)<len(h):continue
        sid=r[h.index(pre+'ID')];v={}
        if sid=='3024':
            assert r[h.index(pre+'CasterCheckNode')]=='0'
            v={'CasterCheckNode':tree.node(0,268,(3024,2,0),'Taoist_Moon'),'OnExCast1':tree.node(0,268,(3024,0,0),'Taoist_Moon'),'OnUnEquip':tree.node(0,268,(3024,1,0),'Taoist_Moon')}
        elif sid in ('6068','6069','6070'):
            v={'OnExCast1':0,'OnCast':tree.node(0,5,name='Taoist_Moon'),'ExCastTime1':0,'HardTime':1500,'HardTimeAffectedByCharLevel':0,'AttackType':3,'JudgeType':0}
            if sid=='6070':v['BeforeEffect']=0 # X1 is added after defense by module.
        elif sid=='60690':
            v={'OnCast':103,'OnExCast1':0,'LockType':3,'AttackType':3,'JudgeType':0,'HardTime':0,'MaxDistance':2560,'MaxGrids':20}
        for k,x in v.items():r[h.index(pre+k)]=str(x)
        if v:changes.append({'id':sid,'rune':r[h.index(pre+'RuneSlotID')],'fields':v})
    assert len(changes)==8,len(changes)
    write_table(a.output/'spell.txt',h,rs,e)
    h,rs,e=read('spell_var.txt');existing={(r[h.index('ID')],r[h.index('RuneSlotID')],r[h.index('Level')]) for r in rs if len(r)>=len(h)}
    for sid in ('6068','6069','6070','60690'):
        for level in range(4):
            key=(sid,'0',str(level))
            found=next((r for r in rs if len(r)>=len(h) and (r[h.index('ID')],r[h.index('RuneSlotID')],r[h.index('Level')])==key),None)
            if found is None:
                d={k:'' for k in h};d.update(ID=sid,RuneSlotID='0',Level=str(level));found=[d[k] for k in h];rs.append(found)
            if sid=='6070':
                assert not found[h.index('Variable1')]
                found[h.index('Variable1')]='X1';found[h.index('Value1')]=str(10+5*level)
    write_table(a.output/'spell_var.txt',h,rs,e)
    h,rs,e=read('aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)};assert '60690' not in existing
    original=next(r for r in audit['client_auras'] if r['TemplateID']=='60690');d={k:original.get(k,'0') or '0' for k in h}
    for k in h:
        if k.startswith(('On','Before','After')) and k.endswith('ID'):d[k]='0'
    d.update(TemplateID='60690',Duration='3000',Interval='0',Delay='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1')
    rs.append([d[k] for k in h]);write_table(a.output/'aura.txt',h,rs,e);tree.write(a.output/'modifier_tree.mdf')
    names=['spell.txt','spell_var.txt','modifier_tree.mdf','npc.txt','pet.txt','new_ai.txt','aura.txt']
    manifest={'input_hashes':{n:hashlib.sha256(src(n).read_bytes()).hexdigest() for n in names},'reference_hashes':hashes,'nodes':tree.added,'changes':changes,'skipped_foreign_attributes':skipped,'basis':'ActualWS2481/2482/2483/2484 exactsame-IDsame-nameC# templates. Native saved pettypes10..13 keepexistingABI, growth/owner inheritance from reference enumerated2..52only; no foreign112import. Nativeproperty37recovery kept, speed8andattack-speed8not blindly copied; locomotion follows owner and attack scheduler1500msreference. Unavoidable reconstructed lifetime30+maxTao seconds capped180; nativepet birthrank/max2rank+1 preserves nativecontract vs reference birth3/max1 contradiction. Real6068/6069/6070normal-targetprojectiles at normal cast completion (actual client HitPoint0), Tao3directjudge0(no dodge),20percentleech module needed. Reference6070flat10/15/20/25. MoonDemonarea/debuff,幻灵swap,月神extraHP,spirit-formguard and all lifecycle/WS/GUI remain pending. No deployment.','gui_verified':False,'ws_verified':False}
    manifest['later_additions']='MoonDemon actual6069hit:reference50%60690areaattack plus3s60690debuff; accordingtoWSdescription20%outgoingphysical/stab/archeryreduction, not blindforeigneffectclassification. MoonGod ownHP doubled(explicitWSextraHP reconstruction), ownX1flat10/15/20/25afterdefense rather than duplicatingpreflat. Native3024X1=9500..9200interpretedidleownerremainingdamagerate whilevalidsavedMoonexists. Runeunequipcleanup preserves other corepets.幻灵swap/spirit-formanimationandallWSvalidationstillpending.'
    (a.output/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(a.output)
if __name__=='__main__':main()
