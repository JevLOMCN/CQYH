"""Append native trap graphs; preserve every unrelated skill and modifier."""
from pathlib import Path
import json,hashlib
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    out=BASE/'archer-mines-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(ROOT/'setting/modifier_tree.mdf')
    roots={r:tree.chain([tree.node(0,7,(20470+r,0,v),'Archer_PlaceMine') for v in range(1,6)]) for r in range(3)}
    effects={r:tree.node(1,4,(20470+r,0,(1,'X1')),'Archer_MineSlowOnHit') for r in range(2)}
    blade_damage=tree.node(1,1,(0,(1,'X1'),0),'Archer_BladeDamage')
    scans={}
    for r in range(2):
        check=tree.node(2,3,name='Archer_MineCollision')
        hit=tree.node(2,2,name='Archer_MineDamage')
        field=tree.node(2,1,(20471 if r==0 else 20475,0,0),'Archer_MineSlowField')
        tree.link(check,yes=hit);tree.link(hit,parent=check,next=field);scans[20470+r]=check
    scans[20472]=tree.node(2,2,name='Archer_BladePeriodicDamage')
    fields={20473:tree.node(2,23,(20470,0,1000),'Archer_NormalFieldSlow'),
            20474:tree.node(2,23,(20471,0,1000),'Archer_FrostFieldSlow')}
    children={20471:tree.node(0,7,(20473,0,0),'Archer_NormalFieldCreate'),
              20475:tree.node(0,7,(20474,0,0),'Archer_FrostFieldCreate')}
    sh,sr,se=read_table(ROOT/'setting/spell.txt');changed=[]
    for row in sr:
        if len(row)<len(sh):continue
        get=lambda key:row[sh.index('SpellCommonAttribute.'+key)]
        ident=get('ID')
        if ident=='2047':
            r=int(get('RuneSlotID'));assert r in roots and get('OnExCast1')=='103'
            row[sh.index('SpellCommonAttribute.OnExCast1')]=str(roots[r])
            row[sh.index('SpellCommonAttribute.AfterEffect')]=str(effects[r] if r<2 else 0)
            if r==2:row[sh.index('SpellCommonAttribute.BeforeEffect')]=str(blade_damage)
            changed.append({'spell':2047,'rune':r,'root':roots[r]})
        elif ident.isdigit() and int(ident) in children:
            values={'LockType':'3','OnCast':str(children[int(ident)]),'OnExCast1':'0','BeforeEffect':'0','AfterEffect':'0',
                    'SelfCoolDown':'0','GroupCoolDown':'','InitialCostValue':'0','InitialCostValuePct':'0'}
            for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
    mh,mr,me=read_table(ROOT/'setting/missile.txt')
    for row in mr:
        if len(row)<len(mh) or not row[mh.index('ID')].isdigit():continue
        ident=int(row[mh.index('ID')])
        if ident in scans:
            row[mh.index('OnCollisionID')]=str(scans[ident] if ident!=20472 else 0)
            if ident==20472:row[mh.index('OnTimeupID')]=str(scans[ident])
        if ident in fields:
            row[mh.index('OnTimeupID')]=str(fields[ident])
    ah,ar,ae=read_table(ROOT/'setting/aura.txt')
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    import csv,io
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for ident,frames in ((20470,3),(20471,6)):
        assert not any(len(r)>ah.index('TemplateID') and r[ah.index('TemplateID')]==str(ident) for r in ar)
        slow=tree.chain([tree.node(0,1,(attr,(frames*1000+15)//16,0),'Archer_TrapSlow') for attr in (18,19)])
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(ident)].items() if k in row and v!=''})
        row.update(TemplateID=str(ident),Group='20470',Category='2',TimeCover='1',StackResetTime='1',
                   StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
                   InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='1',OnAppendID=str(slow))
        ar.append([row[k] for k in ah])
    assert len(changed)==3
    for name,h,rs,enc in [('spell.txt',sh,sr,se),('aura.txt',ah,ar,ae),('missile.txt',mh,mr,me)]:write_table(out/name,h,rs,enc)
    tree.write(out/'modifier_tree.mdf')
    manifest={'staged_only':True,'spells':changed,'nodes':tree.added,
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','missile.txt','modifier_tree.mdf')},
      'basis':'WS description: five traps ahead, consumed on trigger with damage and slow field; blade rune persists and damages on native 2000ms interval without slow. C# confirms30s traps and6s fields. Existing native/client missile IDs retained.',
      'reconstruction':'Five forward consecutive grids; frost slow is6 frames versus3 base, a documented stronger-effect reconstruction because client parameter table has no magnitude. No claim of recovered official modifier graph.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'output':str(out),'nodes':len(tree.added),'variants':len(changed)}))
if __name__=='__main__':main()
