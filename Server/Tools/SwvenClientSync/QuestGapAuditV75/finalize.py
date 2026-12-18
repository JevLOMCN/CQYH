from pathlib import Path
import sys,json,re,collections,hashlib
H=Path(__file__).parent;REPO=Path('D:/1.05/1.05CQYH/CQYH');COMMON=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig');sys.path.insert(0,str(REPO/'Server/Tools/SwvenSettingsSync'))
from stage_quest_alignment import keyed,QUEST_KEY,staged_row,native_scalar_columns
_,client=keyed(H/'current-client/quest_green.txt',True,QUEST_KEY);parsed,native=keyed(COMMON/'setting/quest.txt',False,QUEST_KEY)
tri=json.loads((H/'FULL_TRIAGE.json').read_text(encoding='utf-8'));records=tri['quests'];groups=json.loads((H/'GROUPS.json').read_text(encoding='utf-8'))
varquests=collections.defaultdict(list)
for qid,row in client.items():
 for i in range(1,11):
  if row.get(f'CheckVar.CheckVarType{i}')=='vtRole':varquests[int(row[f'CheckVar.CheckVarID{i}'])].append({'id':qid,'name':row['QuestName'],'installed':qid in native,'required':row.get(f'CheckVar.CheckVarCnt{i}')})
direct=collections.defaultdict(list);dynamic=[]
paths=list((REPO/'Server/NewServer/src/gameworld').rglob('*.cpp'))+list((REPO/'Server/NewServer/src/gameworld').rglob('*.inc'))+list((COMMON/'script').rglob('*.lua'))
for p in paths:
 try:s=p.read_text(encoding='utf-8-sig')
 except UnicodeError:
  try:s=p.read_text(encoding='gb18030')
  except UnicodeError:continue
 for number,line in enumerate(s.splitlines(),1):
  if line.lstrip().startswith(('--','//')) or 'GetAchievementList' in line:continue
  for m in re.finditer(r'(?::|->|\.)\s*(SetVariable|AddVariable)\s*\(\s*([^,()]+)',line):
   arg=m[2].strip();e={'path':str(p),'line':number,'argument':arg,'code':line.strip()[:360]}
   if re.fullmatch(r'\d+',arg):direct[int(arg)].append(e)
   else:dynamic.append(e)
varsreport=[]
for index,quests in sorted(varquests.items()):varsreport.append({'role_index':index,'quests':quests,'direct_numeric_write_sites':direct.get(index,[]),'producer_status':'direct numeric writes found; business path must be checked' if direct.get(index) else 'no direct numeric producer in current source/runtime Lua; named/data-driven writers require explicit tracing'})
(H/'ROLE_EVENT_AUDIT.json').write_text(json.dumps({'variables':varsreport,'unresolved_dynamic_writer_count':len(dynamic),'dynamic_writer_sites':dynamic,'note':'Source includes in-flight candidates; runtime Lua and installed quest hash are frozen separately. No absence claim relies solely on numeric search.'},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
scalar=native_scalar_columns(REPO/'Server/Common/fusion/src/data/quest_data.cpp');rows={i:staged_row(client[i],None,parsed['headers'],scalar) for i in [2011,2012]}
(H/'PROPOSED_NATIVE_ROWS_2011_2012.json').write_text(json.dumps({'rows':rows,'header_columns':len(parsed['headers']),'source_quest_sha256':parsed['sha256'],'not_applied':True,'source':'current live Green member; standalone row proposal only'},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
queued={1569,1570,1571,10000280,10000281};counts=collections.Counter();roleids=set()
for x in records:
 if x['id'] in queued:key='queued_veteran_or_rift'
 elif x['range']=='repeat-extended':key='high_id_save_extension_required'
 elif x['range'] in ['bounty','emergency']:key='activity_or_generator_required'
 elif x['variables']:key='event_producer_or_variable_semantics_required'
 elif x['reference_blockers']:key='npc_monster_item_reference_required'
 elif any(v!='realm-specific visibility has no verified native policy' for v in x['route_or_schema_blockers']):key='start_completion_or_schema_route_required'
 elif x['version_flags']:key='realm_visibility_rule_required'
 elif x['missing_links']:key='whole_prerequisite_chain_required'
 else:key='standalone_candidate_after_business_review'
 x['primary_category']=key;counts[key]+=1
(H/'CLASSIFIED_QUESTS.json').write_text(json.dumps({'exclusive_primary_counts':dict(counts),'records':records},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
summary={**tri['summary'],'exclusive_primary_counts':dict(counts),'business_groups':len(groups),'green_role_variable_indices':len(varquests),'installed_same_role_conditions':[i for i in [459,473,485,499,500] if i in native],'safe_standalone_proposals':[2011,2012],'probe_run':False,'shared_tables_changed':False,'runtime_gs_sha256':hashlib.sha256((COMMON.parent/'gameserver/gameserver64.exe').read_bytes()).hexdigest().upper()}
(H/'AUDIT_SUMMARY.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8')
print(json.dumps(summary))
