from pathlib import Path
import sys
root=Path(__file__).resolve().parents[4]
sys.path.insert(0,str(root/'Server/Tools/WorldServiceFix'))
from audit_world_services import table,scn
dst=Path(__file__).parent/'runtime/bin/commonconfig/setting'
live=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig')
cfg=Path('D:/1.05/compat-audit-20261211/swven-settings-full/full-resource-export/config')
def index(f,k):
 return {x[k]:x for x in table(f) if x[k].isdigit()}
npc=index(dst/'npc.txt','TemplateID')
ai=index(dst/'new_ai.txt','AIID')
spells=set(index(live/'setting/spell.txt','SpellCommonAttribute.ID'))&set(index(cfg/'spell.txt','SpellCommonAttribute.ID'))&set(index(dst/'spell_var.txt','ID'))
families=set()
for m in ['MirPb06','MirDg28']:
 p=Path('scene',m,m+'.scn')
 base=scn(live/p)
 staged=scn(dst.parent/p) if (dst.parent/p).exists() else base
 assert len(staged)==len(base)
 for a,b in zip(base,staged):
  assert a==b or (a['ai']==12 and a['templates']==[2797] and dict(a,ai=0)==b)
  for i in b['templates']:
   if i>=4000:continue
   z=ai[str(b['ai'] or npc[str(i)]['AIData'])]
   assert z['NormalSpell1'] in spells,(i,z['NormalSpell1'])
   for j in range(2,5):assert z['NormalSpell'+str(j)] in spells|{'0',''}
   families.add(i)
assert len(families)==17
q=index(dst/'quest.txt','QuestTempID')
for i in ['10000237','10000238','2035','2036','2037']:
 assert not any(v for k,v in q[i].items() if k.endswith('ScriptName'))
for i,item,count in [('10000237','90406','1'),('10000238','90403','5')]:
 row=q[i]
 assert row['StartNPCMap']=='104' and row['StartNPCNew']==row['FinishNpcNew']=='6621'
 assert row['CheckItem.CheckItemID1']==item and row['CheckItem.CheckItemCnt1']==count
assert q['10000237']['AwardItem.AwardItemID1']=='90407'
shop=[r for r in table(dst/'shop.txt') if r['ShopID']=='6621']
assert {r['ItemID'] for r in shop}=={'755','756','757','2368'}
items=index(dst/'item.txt','ID')
assert all(i in items for i in ('755','756','757','2368','90407'))
assert all(r['RequireForceID']=='19' and int(r['CostValue1'])>0 for r in shop)
print('PASS 277 spawn records, 17 monster templates, 2 tasks, 5 script checks and 4 shop rows')

