"""Stage only missing Kick distance and Critical client event timings, preserving current data."""
from pathlib import Path
import hashlib,json
from native_config import Modifiers,read_table,write_table
SETTING=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting')
OUT=Path('D:/1.05/compat-audit-20261204/rogue-followup');OUT.mkdir(exist_ok=True)
tree=Modifiers(SETTING/'modifier_tree.mdf');cue=tree.node(0,159,(0,0,0),'RogueCriticalVisualOnly')
h,rows,enc=read_table(SETTING/'spell.txt');changes=[]
for row in rows:
 if len(row)!=len(h) or row[h.index('SpellCommonAttribute.ID')]!='1930':continue
 rune=int(row[h.index('SpellCommonAttribute.RuneSlotID')]);old=row[h.index('SpellCommonAttribute.OnExCast1')]
 assert old=='101',('unexpected critical damage chain',rune,old)
 for key,value in [('OnExCast1','0'),('OnExCast2',old),('OnExCast3',str(cue))]:row[h.index('SpellCommonAttribute.'+key)]=value
 changes.append({'spell':1930,'rune':rune,'damage_effect_serial':1,'visual_only_effect_serial':2})
assert changes
write_table(OUT/'spell.txt',h,rows,enc)
h,rows,enc=read_table(SETTING/'spell_var.txt');count=0
for row in rows:
 if len(row)!=len(h) or row[h.index('ID')]!='1536' or not row[h.index('Level')].isdigit():continue
 rank=int(row[h.index('Level')]);assert 0<=rank<=3
 pairs=[(h.index('Variable'+str(i)),h.index('Value'+str(i))) for i in range(1,13)]
 existing=next(((k,v) for k,v in pairs if row[k]=='X4'),None)
 k,v=existing or next((k,v) for k,v in pairs if not row[k]);row[k]='X4';row[v]=str(rank+1);count+=1
assert count==16,count
write_table(OUT/'spell_var.txt',h,rows,enc);tree.write(OUT/'modifier_tree.mdf')
manifest={'input_sha256':{n:hashlib.sha256((SETTING/n).read_bytes()).hexdigest() for n in ['spell.txt','spell_var.txt','modifier_tree.mdf']},'critical':changes,'kick_rows':count,'kick_distance_grids':[1,2,3,4],'new_nodes':tree.added,'no_deployment':True}
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8');print(json.dumps(manifest))
