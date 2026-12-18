from pathlib import Path
import collections,hashlib,json,re,struct
ROOT=Path(__file__).resolve().parent;REPO=Path('D:/1.05/1.05CQYH/CQYH')
def read(p):return json.loads(Path(p).read_text('utf-8-sig'))
def digest(p):
 p=Path(p);return {'path':str(p),'bytes':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest().upper()}
data=read(ROOT/'ALL_PLAYER_ABILITIES.json');assert data['packages']==372 and len(data['rows'])==2589 and not data['errors']
names=['战士','法师','刺客','弓手','道士','龙枪','妖师'];bases=[1030,2530,1530,2040,3000,1200,3200]
selectors=read(ROOT/'SELECTORS.json');summary=[]
for cls,selector in enumerate(selectors):
 base=bases[cls];row=next(r for r in data['rows'] if r['id']==base)
 summary.append({'class':cls,'name':names[cls],'basic':base,'basic_explicit_clientFirst':row['explicitClientFirst'],
                 'selector':selector['selector'],'native_known_attack_ids':sorted({v['id'] for v in selector['known_spell_references']}),
                 'left_assignable_variants':len([r for r in data['rows'] if r['member'].split('\\')[3].startswith(f'{[1,2,4,3,5,6,7][cls]:02d}_') and 'CanLMouseEquip=true' in r['client']])})
log=Path('C:/CQYH/swvenClassis/Logs/swven-20261213-073855-c67d59f0/role-dispatch-23280.log')
records=[]
for line in log.read_text('utf-8',errors='replace').splitlines():
 if not line.startswith('SorcererPrepare ') or 'role=192 spell=3201 ' not in line:continue
 match=re.match(r'(.+) before=\{(.+)\} after=\{(.+)\};',line)
 if not match:continue
 head,before,after=match.groups();value=lambda s,n:int(re.search(r'\b'+n+r'=(-?\d+)',s)[1])
 records.append({'rune':value(head,'rune'),'wire_serial':value(head,'serial'),'before_serial':value(before,'serial'),'before_state':value(before,'state'),
                 'after_state':value(after,'state'),'weapon':value(after,'weapon'),'attitude':value(after,'attitude'),'model':value(after,'model'),
                 'clientFirst_unread':all(v=='-1' for v in re.findall(r'clientFirst=(-?\d+)',after))})
groups=collections.Counter((r['rune'],r['before_state'],r['after_state'],r['weapon'],r['attitude'],r['model']) for r in records)
assert any(r['rune']==0 and r['after_state']==0 for r in records) and any(r['rune']==1 and r['after_state']==1 for r in records)
animation=[]
for item in read(ROOT/'LIVE_GENDER_INPUTS.json'):
 j=read(item['source_json']);objects={r['index']:r for r in j['records']}
 for pose in ['UM','WP_Up']:
  a=next(r for r in j['records'] if r['name']==pose and r['cls']=='AnimSet');raw=bytes.fromhex(next(p['data'] for p in a['properties'] if p['name']=='Sequences'))
  assert len(raw)==4+4*struct.unpack_from('<I',raw)[0];available=set()
  for (ref,) in struct.iter_unpack('<i',raw[4:]):
   seq=objects.get(ref-1) if ref>0 else None
   p=next((p for p in seq['properties'] if p['name']=='SequenceName'),None) if seq else None
   if p:
    index,number=struct.unpack('<ii',bytes.fromhex(p['data']));available.add(j['names'][index]+('_'+str(number-1) if number else ''))
  for name in ['Cast_DemonBall_New_1','Cast_DemonBall_New_2']:
   assert name in available,(item['member'],pose,name)
   animation.append({'member':item['member'],'pose':pose,'animation':name,'resolved':True})
files=[ROOT/'production/warrior_skills.obj',ROOT/'production/spear_skills.obj',ROOT/'production/role.obj',ROOT/'production/char_spell.obj',
       REPO/'Server/NewServer/src/gameworld/object/warrior_skills.cpp',REPO/'Server/NewServer/src/gameworld/object/spear_skills.cpp',
       REPO/'Server/Common/define/ws_physical_cadence_policy.h',REPO/'Server/NewServer/src/gameworld/object/role.cpp',REPO/'Server/NewServer/src/gameworld/object/char_spell.cpp']
manifest={'candidate':'v63 seven-class leftclick prepare','files':[digest(p) for p in files],
          'all_player_packages':372,'all_ability_templates':2589,'resource_parse_errors':0,'actual_selector_checks':31884,'actual_enum_cadence_checks':214,
          'production_objects_compiled':True,'classes':summary,'animation_reference_checks':animation,
          'log':digest(log),'log_rows':len(records),'log_groups':[{'rune':k[0],'before_state':k[1],'after_state':k[2],'weapon':k[3],'attitude':k[4],'model':k[5],'count':n} for k,n in sorted(groups.items())],
          'client_first_unknown_in_runtime_log':True,'runtime_serial_same_count':sum(r['wire_serial']==r['before_serial'] for r in records),
          'sorcerer_manifests':[str(ROOT.parent/'v63-sorcerer/SORCERER_CANDIDATE_MANIFEST.json'),str(ROOT.parent/'v63-sorcerer-3217/SORCERER_CANDIDATE_MANIFEST.json')],
          'shared_runtime_additional_finding':'ws_privilege_runtime::MainSpell auto-assist prioritizes3217 over3201, opposite to manual left-click. Reported to root; not changed by this subtask.',
          'source_changed_functions':['cqyh::warrior::SelectAttack','cqyh::spear::SelectAttack'],'rendered_gui_verified':False,'existing_player_mutation':False,'remote_used':False,'deployed_by_this_agent':False}
(ROOT/'CANDIDATE_MANIFEST.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n','utf-8')
print(json.dumps({'objects':manifest['files'][:2],'log_rows':len(records),'groups':manifest['log_groups'],'gender_pose_references':len(animation)},ensure_ascii=True))
