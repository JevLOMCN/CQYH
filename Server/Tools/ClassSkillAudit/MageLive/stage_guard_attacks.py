"""Restore exact reference Eagle/Tiger attacks, preserving unrelated NPC AI."""
from pathlib import Path
import argparse,hashlib,json,sys
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
from native_config import Modifiers,read_table,write_table

def main():
    p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    tree=Modifiers(a.source/'modifier_tree.mdf');changes=[]
    h,rs,e=read_table(a.source/'spell.txt')
    for row in rs:
        d=dict(zip(h,row));sid=d.get('SpellCommonAttribute.ID')
        if sid not in ('3834','3835'):continue
        assert (sid=='3835' and d['SpellCommonAttribute.OnCast'] in ('','0','101')) or (sid=='3834' and d['SpellCommonAttribute.OnCast'] in ('','0')),'Review existing attack before replacing'
        edits=({'OnCast':101,'MaxDistance':768,'MaxGrids':6} if sid=='3835' else
               {'OnExCast1':103,'LockType':5,'RangeType':7,'RangeParam1':3,'MaxTargetCount':5,'IgnoreObstacle':1})
        for key,value in edits.items():
            i=h.index('SpellCommonAttribute.'+key);changes.append(dict(table='spell',id=sid,field=key,before=row[i],after=str(value)));row[i]=str(value)
    write_table(a.output/'spell.txt',h,rs,e);tree.write(a.output/'modifier_tree.mdf')
    h,rs,e=read_table(a.source/'new_ai.txt');base=next(dict(zip(h,r)) for r in rs if r[h.index('AIID')]=='4020');defaults=next(dict(zip(h,r)) for r in rs if r[h.index('AIID')]=='0')
    rs=[r for r in rs if r[h.index('AIID')] not in ('9911','9912')]
    for ai,spell,pref,chase,cd in ((9911,3835,640,768,1500),(9912,3834,64,128,2500)):
        row={k:base[k] or defaults[k] for k in h}
        row.update(AIDescription='Mage capture '+str(spell),AIID=str(ai),NormalSpell1=str(spell),NormalSpell1Chance='10000',NormalSpell1CDTime=str(cd),NormalSpell2='0',NormalSpell2Chance='0',NormalSpell2CDTime='0',PreferDistance=str(pref),ChaseThreshold=str(chase))
        assert row['ScriptName']=='default'
        assert (Path(r'D:\1.05\server-runtime-ws\bin\commonconfig\script\newai')/row['ScriptName']/'main.lua').is_file(),'AI script missing'
        assert 'Server' not in row.values() and 'Client' not in row.values(),'Metadata row is not a default data row'
        for k in h:
            if k not in ('AIDescription','Head','ScriptName'):int(row[k] or '0')
        rs.append([row[k] for k in h])
    write_table(a.output/'new_ai.txt',h,rs,e)
    h,rs,e=read_table(a.source/'npc.txt')
    for row in rs:
        d=dict(zip(h,row));ident=d.get('TemplateID')
        if ident not in ('1091','1191','1192'):continue
        i=h.index('AIData');value='9912' if ident=='1192' else '9911';changes.append(dict(table='npc',id=ident,field='AIDataID',before=row[i],after=value));row[i]=value
        # Undo this tool's earlier edit to the unused client metadata column.
        meta=h.index('AIDataID')
        if row[meta] in ('9911','9912'):row[meta]={'1091':'4014','1191':'4020','1192':'4020'}[ident]
    write_table(a.output/'npc.txt',h,rs,e)
    manifest=dict(input_hashes={n:hashlib.sha256((a.source/n).read_bytes()).hexdigest() for n in ('spell.txt','modifier_tree.mdf','new_ai.txt','npc.txt')},changes=changes,nodes=tree.added,
        basis='Reference1191/1091 names Eagle and1192 Tiger explicitly bind3835/3834. Native NPC loader reads AIData, not client metadata AIDataID. Guard AIData1191/1192 inherited no attack; reference3835/3834 rows were empty. Separate9911/9912 preserve unrelated original AI. Eagle3835 tracks real target via existing101; Tiger3834 native1600ms Ex timing retained with existing103 Scan+Damage chain and reference max5 area. Char6 alone does not perform a scan. Native authored preparation/hard time and existing NPC stats retained; no owner-stat copying or invented attack IDs.',
        ws_verified=False,gui_verified=False)
    (a.output/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
if __name__=='__main__':main()
