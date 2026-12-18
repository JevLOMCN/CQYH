from pathlib import Path
import json,re,copy,hashlib
S=Path(__file__).resolve().parent
stock=json.loads((S/'assets/component-audit.json').read_text('utf-8'))
new=json.loads((S/'candidate-audit/component-audit.json').read_text('utf-8'))
plan=json.loads((S/'hitgroup-patchplan.json').read_text('utf-8'))
def key(r):return r['package'],r['name'],r['outer'],r.get('ref'),r.get('spell')
assert len(stock)==len(new)
before={key(r):r for r in stock};after={key(r):r for r in new};assert before.keys()==after.keys()
edits={(r['package'],r['object']) for r in plan['changes']}
changed=0;unchanged=0
for k,a in before.items():
 b=copy.deepcopy(after[k]);a=copy.deepcopy(a)
 if (a['package'],a['name']) in edits and a.get('spell'):
  assert a['hitgroups']!=b['hitgroups'];a.pop('hitgroups');b.pop('hitgroups');changed+=1
 else:unchanged+=1
 assert a==b,k
assert changed==56
damage=next(r for r in new if r.get('cls')=='DamageProcessData')['properties']['DamageEffectList']
generic={r['ref']:r for r in new if r['package']=='GamePlayData' and r.get('ref')}
def wounds(ref):
 r=generic.get(ref)
 if not r:return []
 p=r['properties']
 if r['cls']=='AbilityAnimationComponent':
  assert p.get('bForcePlay') is False and p.get('AnimLevel')=='EAL_LowWound'
  return p['Anims']
 return [v for n in p.get('ActionsComponentList',[]) for v in wounds(n['Component']['ref'])]
coverage=[]
for row in new:
 if not row.get('spell') or not row['package'].startswith('32'):continue
 text=(S/'candidate-audit'/(row['package']+'.txt')).read_text('utf-8')
 block=next(s for s in text.split('OBJECT ') if s.startswith(row['name']+' CLASS MMOAbility '))
 if 'AttackType=' not in block.splitlines()[1]:continue
 for weapon in ['EWT_Weapon_0','EWT_Weapon_13']:
  group=next((g for g in row['hitgroups'] if g.get('WeaponType')==weapon),None)
  assert group is not None,(row['spell'],row['name'],weapon)
  hit=group['WeaponHitType'];assert hit!='EWHT_HitType0'
  for result in [6,7]:
   response=next(r for r in damage if r.get('ResultType')=='DRT_Result'+str(result) and r.get('WeaponHitType')==hit and r.get('DirectionType')=='EHDT_Type0' and r.get('ElementaryType')=='EETT_Elementary0')
   anims=[a for effect in response['EffectList'] for a in wounds(effect['ref'])]
   assert set(anims)==({'Wound1','Wound2'} if result==6 else {'Woundcritical1','Woundcritical2'}),(row['spell'],result,hit,anims)
   coverage.append(dict(package=row['package'],spell=row['spell'],object=row['name'],weapon=weapon,result=result,hit_type=hit,animations=anims))
report=dict(changed_templates=changed,unchanged_audited_objects=unchanged,attack_templates=len(coverage)//4,normal_critical_weapon_cases=len(coverage),coverage=coverage,gui_verified=False)
(S/'HITGROUP_SEMANTIC_CHECKS.json').write_text(json.dumps(report,indent=2,ensure_ascii=False),'utf-8')
print(f'PASS: {changed} selected templates; {unchanged} audited objects unchanged; {len(coverage)//4} attacking templates x weapons0/13 x normal/critical = {len(coverage)} existing Wound response paths; no force-play/global data changes.')
