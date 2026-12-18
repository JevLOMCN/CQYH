from pathlib import Path
import sys,json,collections,re
H=Path(__file__).parent;sys.path.insert(0,'D:/1.05/1.05CQYH/CQYH/Server/Tools/SwvenSettingsSync')
from stage_quest_alignment import keyed,QUEST_KEY,spawn_maps,integer
from audit_settings import table
from audit_world_services import scn
COMMON=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig');_,q=keyed(H/'current-client/quest_green.txt',True,QUEST_KEY);_,cq=keyed(H/'current-client/npc.txt',True,'TemplateID');_,nq=keyed(COMMON/'setting/npc.txt',False,'TemplateID');active,_=spawn_maps(COMMON,[])
tri=json.loads((H/'FULL_TRIAGE.json').read_text(encoding='utf-8'));missing={x['id']:x for x in tri['quests']};groups=collections.defaultdict(list)
for x in missing.values():groups[x['index'].split('.')[0]].append(x)
output=[]
for name,rows in sorted(groups.items(),key=lambda x:(-len(x[1]),x[0])):
 output.append({'group':name,'count':len(rows),'ids':[x['id'] for x in rows],'ranges':dict(collections.Counter(x['range'] for x in rows)),'role_var_indices':sorted({v['index'] for x in rows for v in x['variables'] if v['type']=='vtRole'}),'without_reference_blockers':sum(not x['reference_blockers'] for x in rows),'missing_npc_templates':sorted({v['npc'] for x in rows for v in x['npcs'] if not v['template_exists']}),'npcs_without_auto_sources':sorted({v['npc'] for x in rows for v in x['npcs'] if not v['auto_maps']}),'required_bindings':sum(any('Binded' in k and v not in ('','0') for k,v in x['rewards'].items()) for x in rows)})
(H/'GROUPS.json').write_text(json.dumps(output,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
keys={6999,6998,7134,6098,9679,4808,6500,9674,6401,6574,6575};loc=collections.defaultdict(list)
base=H.parent/'map-npc/client-export/native-world/scene';scene_table=table(COMMON/'setting/scene.txt');header=scene_table['headers']
for values in scene_table['rows']:
 row=dict(zip(header,values));sid=row.get('SceneID','');name=row.get('ConfigName','');p=base/name/(name+'.scn')
 if not sid.isdigit() or not p.exists():continue
 try:
  for point in scn(p):
   for template in point['templates']:
    if template in keys:loc[template].append({'map':int(sid),'config_name':name,**point})
 except (ValueError,AssertionError):pass
res={}
for npc in sorted(keys):
 res[npc]={'client_name':cq.get(npc,{}).get('DisplayName',''),'client_row':cq.get(npc),'native_template':npc in nq,'native_auto_maps':sorted(active.get(npc,[])),'client_points':loc.get(npc,[])}
(H/'PROPOSED_NPC_SOURCES.json').write_text(json.dumps(res,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
required={}
for qid in missing:
 row=q[qid]
 for i in range(1,5):
  group=integer(row,f'CheckKillNpc.CheckKillNpcGroupId{i}');scene=integer(row,f'CheckKillNpc.CheckKillNpcMap{i}')
  if not group:continue
  key=(group,scene);entry=required.setdefault(key,{'group':group,'map':scene,'quests':[]});entry['quests'].append(qid)
for (group,scene),entry in required.items():
 members=[i for i,row in cq.items() if integer(row,'GroupID')==group];native=[]
 for i in members:
  if i in nq:native.append({'template':i,'name':nq[i].get('DisplayName',''),'native_group':integer(nq[i],'GroupID'),'auto_on_required_map':scene in active.get(i,[]),'auto_maps':sorted(active.get(i,[]))})
 entry['client_members']=members;entry['native_members']=native;entry['native_live_on_required_map']=[x['template'] for x in native if x['auto_on_required_map']];entry['missing_templates']=[i for i in members if i not in nq]
(H/'GROUP_TARGET_GAPS.json').write_text(json.dumps(list(required.values()),ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
print('groups',len(output),'monster-group/map pairs',len(required))
for i,r in res.items():print('NPC',i,ascii(r['client_name']),'native',r['native_template'],'points',[(x['map'],x['auto'],x['x'],x['y'],x['z']) for x in r['client_points'][:5]])
