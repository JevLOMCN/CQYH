"""Read-only full Green missing-task triage, including actual static spawn coverage."""
from pathlib import Path
import sys,json,re,collections
H=Path(__file__).parent;REPO=Path('D:/1.05/1.05CQYH/CQYH');SET=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting');COMMON=SET.parent
sys.path.insert(0,str(REPO/'Server/Tools/SwvenSettingsSync'))
from stage_quest_alignment import keyed,QUEST_KEY,spawn_maps,reference_errors,range_of,integer,item_catalog,supported_ids,unsupported
from audit_settings import table
_,c=keyed(H/'current-client/quest_green.txt',True,QUEST_KEY);_,n=keyed(SET/'quest.txt',False,QUEST_KEY)
active,scenes=spawn_maps(COMMON,[]);nt=table(SET/'npc.txt');npcs={};groups=collections.defaultdict(set)
for values in nt['rows']:
 row=dict(zip(nt['headers'],values));sid=row.get('TemplateID','')
 if sid.isdigit():
  npcs[int(sid)]=row
  if row.get('GroupID','').isdigit():groups[int(row['GroupID'])].update(active.get(int(sid),set()))
items=item_catalog(SET);refs=set(npcs),set(groups),groups,active,scenes,items,supported_ids(SET/'doodad.txt','ID'),supported_ids(SET/'aura.txt','TemplateID'),supported_ids(SET/'title.txt','ID')
records=[];conditional=collections.defaultdict(set)
from audit_world_services import scn
for row in table(SET/'scene.txt')['rows']:
 d=dict(zip(table(SET/'scene.txt')['headers'],row));sid=d.get('SceneID','');name=d.get('ConfigName','');path=COMMON/'scene'/name/(name+'.scn')
 if sid.isdigit() and path.exists():
  try:
   for p in scn(path):
    if p['auto']!=1:
     for tpl in p['templates']:conditional[tpl].add(int(sid))
  except (AssertionError,ValueError):pass
for qid,row in sorted(c.items()):
 if qid in n:continue
 reasons=unsupported(row,qid,None)
 # These two old staging restrictions already have production sidecars; report
 # the actual required per-row binding separately instead of calling it absent.
 reasons=[x for x in reasons if x!='item binding differs from native quest schema']
 ref=reference_errors(row,refs,set(c)|set(n))
 variables=[]
 for pos in range(1,11):
  typ=row.get(f'CheckVar.CheckVarType{pos}','');idx=integer(row,f'CheckVar.CheckVarID{pos}',-1);count=integer(row,f'CheckVar.CheckVarCnt{pos}')
  if typ not in ('','vtInvalid') and idx>=0:variables.append({'type':typ,'index':idx,'required':count,'description':row.get(f'CheckVar.Description{pos}','')})
 loc=[]
 for col in ['StartNPCNew','FinishNpcNew','TalkNpcID']:
  npc=integer(row,col)
  if npc:loc.append({'field':col,'npc':npc,'name':npcs.get(npc,{}).get('DisplayName',''),'template_exists':npc in npcs,'auto_maps':sorted(active.get(npc,[])),'conditional_maps':sorted(conditional.get(npc,[]))})
 missinglinks=[integer(row,x) for x in ['PreQuestTempID1','PreQuestTempID2','AutoStartNextID'] if integer(row,x)>0 and integer(row,x) not in n]
 flags={k:row.get(k,'') for k in ['CheckVersion','HideInVersion','CloseVersion','IsRemoteServerQuest'] if row.get(k,'') not in ('','0')}
 data={'id':qid,'name':row['QuestName'],'index':row.get('Index'),'range':range_of(qid),'class_limit':row.get('ClassLimit'),'level_min':row.get('MinLevelLimit'),'level_max':row.get('MaxLevelLimit'),'version_flags':flags,'missing_config':True,'route_or_schema_blockers':reasons,'reference_blockers':ref,'variables':variables,'npcs':loc,'missing_links':missinglinks,'rewards':{k:v for k,v in row.items() if k.startswith(('Award','Selectable')) and v not in ('','0','-1')},'objectives':{k:v for k,v in row.items() if k.startswith(('CheckKillNpc.','CheckKillDoodad.','CheckItem.')) and v not in ('','0','-1')},'finish_type':row.get('FinishType')}
 records.append(data)
summary={'green_total':len(c),'native_total':len(n),'missing_total':len(records),'ranges':dict(collections.Counter(x['range'] for x in records)),'with_variable_objective':sum(bool(x['variables']) for x in records),'with_role_variable':sum(any(v['type']=='vtRole' for v in x['variables']) for x in records),'with_no_reference_blockers':sum(not x['reference_blockers'] for x in records),'with_no_schema_blockers':sum(not x['route_or_schema_blockers'] for x in records),'with_no_schema_or_reference_blockers':sum(not x['route_or_schema_blockers'] and not x['reference_blockers'] for x in records),'with_version_flags':sum(bool(x['version_flags']) for x in records)}
(H/'FULL_TRIAGE.json').write_text(json.dumps({'summary':summary,'quests':records},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
(H/'NPC_COVERAGE.json').write_text(json.dumps({str(k):{'name':npcs.get(k,{}).get('DisplayName',''),'auto_maps':sorted(active.get(k,[])),'conditional_maps':sorted(conditional.get(k,[]))} for k in {l['npc'] for x in records for l in x['npcs']}},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
print(json.dumps(summary))
for x in records:
 if x['id']<2048 and (not x['route_or_schema_blockers'] and not x['reference_blockers'] or x['variables']):print(json.dumps({'id':x['id'],'name':x['name'],'schema':x['route_or_schema_blockers'],'refs':x['reference_blockers'],'vars':x['variables'],'links':x['missing_links']},ensure_ascii=True))
