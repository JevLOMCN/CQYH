"""Normal WS talent tasks/actions/save-reentry on owned disposable roles only."""
from pathlib import Path
import sys,json,struct,secrets,argparse,time,traceback,collections
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked,gm,inventory
from probe_rogue_core import attributes
from probe_services import visit,records
from probe_ws_basics import balances
ap=argparse.ArgumentParser();ap.add_argument('output',type=Path);ap.add_argument('--class-id',type=int,required=True);ap.add_argument('--target-level',type=int,default=20);ap.add_argument('--inject-batch',type=int,default=1);ap.add_argument('--all-slots',action='store_true');ap.add_argument('--combat-effects',action='store_true');ap.add_argument('--prerequisite-fixture',action='store_true');ap.add_argument('--run-owned-transactions',action='store_true');a=ap.parse_args();assert a.run_owned_transactions and 0<=a.class_id<7 and 1<=a.target_level<=30 and 1<=a.inject_batch<=4
audit=Path('D:/1.05/compat-audit-20261127/talent-audit-20261130');costs=json.loads((audit/'talent-conditions.json').read_text(encoding='utf-8'));definitions=json.loads((audit/'talents-seven-classes.json').read_text(encoding='utf-8'));classes=['clsWarrior','clsMage','clsRogue','clsArcher','clsTaoist','clsSpear','clsSorcerer']
report={'success':False,'gui_verified':False,'owned_role_only':True,'class':a.class_id,'prerequisite_fixture':a.prerequisite_fixture,'activation_uses_normal_113_114':True,'progress':[],'expected_errors':[]};c=None
original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
bag={};bag_cursor=0;state_cursor=0;state_values=None
def count(item):
 global bag_cursor
 for k,p in c.received[bag_cursor:]:
  if k in (17,35,128):
   for row in records(p,10 if k==17 else 41 if k==35 else 4):bag[row['container'],row['slot']]=row
  elif k==130:bag.pop((p[2],p[3]),None)
  elif k==129:
   left_pos,right_pos=(p[2],p[3]),(p[4],p[5]);left,right=bag.pop(left_pos,None),bag.pop(right_pos,None)
   for row,pos in ((left,right_pos),(right,left_pos)):
    if row is not None:row.update(container=pos[0],slot=pos[1]);bag[pos]=row
 bag_cursor=len(c.received)
 return sum(row['dur'] for row in bag.values() if row['template']==item and row['container'] in (1,7))
def action(packet,reply,timeout=8,predicate=lambda p:True):
 mark=len(c.received);error=len(c.errors);c.game.send(packet);p=c.wait(reply,seconds=timeout,predicate=predicate);assert p,('missing reply',reply,[k for k,p in c.received[mark:]],c.errors[error:]);return p
def snapshot(packet):
 assert len(packet)==82 and struct.unpack_from('<I',packet,2)[0]==c.role
 return [dict(zip(('level','experience','seal'),struct.unpack_from('<iii',packet,10+i*12))) for i in range(6)]
def latest():
 global state_cursor,state_values
 for k,p in c.received[state_cursor:]:
  if k==360:state_values=snapshot(p)
  elif k==361:
   assert state_values is not None,'Ack before full state'
   slot,level,experience,seal=struct.unpack_from('<iiii',p,2);assert 0<=slot<6;state_values[slot]={'level':level,'experience':experience,'seal':seal}
 state_cursor=len(c.received);assert state_values is not None,'No login/activation360'
 return [dict(row) for row in state_values]
def accept(q,npc):action(struct.pack('<Hiii',113,q,1,npc),164,predicate=lambda p:struct.unpack_from('<I',p,2)[0]==q)
def complete(q):action(struct.pack('<HIi',114,q,-1),166,predicate=lambda p:struct.unpack_from('<I',p,2)[0]==q);c.drain(.2)
def ack(packet,slot=0):
 p=action(packet,361,predicate=lambda p:struct.unpack_from('<i',p,2)[0]==slot);return dict(zip(('level','experience','seal'),struct.unpack_from('<iii',p,6)))
def power():
 p=action(struct.pack('<HI',21,c.role),86,predicate=lambda p:len(p)==10 and struct.unpack_from('<I',p,2)[0]==c.role)
 return struct.unpack_from('<i',p,6)[0]
try:
 c=Tracked(a.class_id);report['role']=c.role;assert c.role!=192;assert all(s['level']==0 for s in latest());gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');base=attributes(c.received);base_power=power()
 locked=latest()[5];mark=len(c.errors);assert ack(struct.pack('<Hii',257,5,0),5)==locked and c.errors[mark:];report['expected_errors']+=c.errors[mark:];report['unactivated_slot_rejected']=True
 assert a.prerequisite_fixture,'Full2039/2040 normal-combat prerequisite runner must run separately; never silently replace it with GM.'
 # Only prerequisite tasks are fixtures. Never GM-complete2041..2046 or call
 # talent activation/upgrade/selection internals; all six use actual WS flows.
 for q in (2039,2040):gm(c,f'accept {q}');gm(c,f'complete {q}')
 base=attributes(c.received);base_power=power();report['baseline_attributes']=base
 npc=visit(c,6493,147);report['npc']=npc
 for slot,q in enumerate(range(2041,2047)):
  gm(c,f'additem {140011+slot} 1');before=count(140011+slot);accept(q,npc['object']);assert latest()[slot]['level']==0
  if slot==0:
   action(struct.pack('<Hi',115,q),165);assert latest()[slot]['level']==0 and count(140011)==before
   accept(q,npc['object']);report['accept_and_abandon_do_not_activate']=True
  complete(q);assert count(140011+slot)==before-1;assert latest()[slot]['level']==1
  if slot==0:
   before_state=latest();before_item=count(140011);mark=len(c.errors);c.game.send(struct.pack('<HIi',114,q,-1));c.drain(.6)
   assert latest()==before_state and count(140011)==before_item and c.errors[mark:];report['expected_errors']+=c.errors[mark:];report['duplicate_quest_complete_no_reset_or_consumption']=True
 report['six_normal_task_activations']=latest();after=attributes(c.received)
 expected=collections.Counter()
 # Native attribute IDs are authoritative in the generated definition table;
 # use names only for selecting matching reference columns here.
 mapping={'catMaxHp':16,'catMaxMp':17,'catPhyDef':2,'catMaxPhyDef':3,'catMagDef':4,'catMaxMagDef':5,'catPhyAtk':6,'catMaxPhyAtk':7,'catMagAtk':8,'catMaxMagAtk':9,'catTaoAtk':10,'catMaxTaoAtk':11,'catStabAtk':12,'catMaxStabAtk':13,'catArcheryAtk':14,'catMaxArcheryAtk':15}
 for slot in range(6):
  for name,values in definitions[str(30+slot*5)][classes[a.class_id]]['attributes'].items():expected[mapping[name]]+=values[1]
 for key,n in expected.items():assert after.get(key,0)-base.get(key,0)==n,('activation attribute',key,base.get(key),after.get(key),n)
 report['activation_attribute_deltas']=dict(expected);assert power()==base_power+6;report['activation_power_delta']=6
 # Missing materials must leave both progression and inventory unchanged.
 before=latest();mark=len(c.errors);p=ack(struct.pack('<Hii',257,0,0));assert p==before[0] and c.errors[mark:];report['expected_errors']+=c.errors[mark:];report['missing_material_no_change']=True
 mark=len(c.errors);assert ack(struct.pack('<Hi',258,0))==before[0] and c.errors[mark:];report['expected_errors']+=c.errors[mark:];report['insufficient_experience_no_change']=True
 for item in (140001,140002,140003):gm(c,f'additem {item} 5000')
 money_before=balances(c)
 for slot in (range(6) if a.all_slots else (0,)):
  while latest()[slot]['level']<a.target_level:
   current=latest()[slot];rule=costs[str(30+slot*5)][str(current['level'])];item=rule['inject_item'];needed=rule['inject_count']
   while current['experience']<rule['experience']:
    batch=min(a.inject_batch,max(1,(rule['experience']-current['experience'])//8))
    if count(item)<needed*batch:gm(c,f'additem {item} {max(1000,needed*batch)}')
    before=count(item)
    for _ in range(batch):c.game.send(struct.pack('<Hii',257,slot,0))
    for _ in range(batch):
     p=c.wait(361,seconds=8,predicate=lambda p:struct.unpack_from('<i',p,2)[0]==slot);assert p,'Missing normal injection acknowledgement';old=current['experience'];current=dict(zip(('level','experience','seal'),struct.unpack_from('<iii',p,6)));assert old<current['experience']<=rule['experience']
    assert before-count(item)==needed*batch;time.sleep(.005 if a.inject_batch>1 else .05)
   before=count(item);mark=len(c.errors);full=ack(struct.pack('<Hii',257,slot,0),slot);assert full==current and count(item)==before and c.errors[mark:];report['expected_errors']+=c.errors[mark:]
   material=rule['breakthrough_item']
   if material and count(material)<rule['breakthrough_count']:
    mark=len(c.errors);before=count(material);denied=ack(struct.pack('<Hi',258,slot),slot);assert denied==current and count(material)==before and c.errors[mark:];report['expected_errors']+=c.errors[mark:]
    gm(c,f"additem {material} {rule['breakthrough_count']-before}")
   before=count(material) if material else 0;next_state=ack(struct.pack('<Hi',258,slot),slot);assert next_state['level']==current['level']+1 and next_state['experience']==0
   if material:assert before-count(material)==rule['breakthrough_count']
   report['progress'].append({'slot':slot,'level':next_state['level'],'breakthrough_item':material,'breakthrough_count':rule['breakthrough_count']})
   print(json.dumps({'role':c.role,'slot':slot,'level':next_state['level']}),flush=True)
  report['level_after_normal_injection_upgrade']=latest()
  if a.target_level==30:
   state=latest()[slot];before_items={i:count(i) for i in (140001,140002,140003,140005)}
   for packet in (struct.pack('<Hii',257,slot,0),struct.pack('<Hi',258,slot)):
    mark=len(c.errors);assert ack(packet,slot)==state and c.errors[mark:];report['expected_errors']+=c.errors[mark:]
   assert {i:count(i) for i in before_items}==before_items

 assert balances(c)==money_before;report['no_unconfigured_money_fee']=True
 assert power()==base_power+sum(row['level'] for row in latest())
 c.drain(.3);upgraded=attributes(c.received);expected_upgrade=collections.Counter()
 for slot,state in enumerate(latest()):
  for name,values in definitions[str(30+slot*5)][classes[a.class_id]]['attributes'].items():expected_upgrade[mapping[name]]+=values[state['level']]
 for key,n in expected_upgrade.items():assert upgraded.get(key,0)-base.get(key,0)==n,('upgraded reference attributes',key,upgraded.get(key),base.get(key),n)
 report['upgrade_attribute_deltas_actual']={key:upgraded.get(key,0)-base.get(key,0) for key in expected_upgrade}
 if a.target_level>=20:
  sun=ack(struct.pack('<Hii',259,0,0));c.drain(.6);sun_attrs=attributes(c.received);assert sun['seal']==0
  moon=ack(struct.pack('<Hii',259,0,1));c.drain(.6);moon_attrs=attributes(c.received);assert moon['seal']==1
  hp=next(s for s in definitions['30'][classes[a.class_id]]['seals'] if s['id']==0)['buff'];effects=json.loads((audit/'reference-buffs.json').read_text(encoding='utf-8'));hp_gain=next(x['零级'] for x in effects[str(hp)]['definition']['属性增减'] if x['属性']==16)
  assert sun_attrs[16]-moon_attrs[16]==hp_gain
  before_power=power();ack(struct.pack('<Hii',259,0,0));sun_power=power();ack(struct.pack('<Hii',259,0,1));moon_power=power();assert moon_power==before_power and moon_power-sun_power==5;report['sun_moon_power_delta']=5
  for _ in range(3):ack(struct.pack('<Hii',259,0,0));ack(struct.pack('<Hii',259,0,1))
  c.drain(.6);assert attributes(c.received)[16]==moon_attrs[16];report['switch_removed_old_hp_and_no_stacking']={'sun_hp_gain':hp_gain,'moon_hp':moon_attrs[16]}
  if a.target_level<30:
   state=latest()[0];before=count(140005);mark=len(c.errors);denied=ack(struct.pack('<Hii',259,0,2));assert denied==state and count(140005)==before and c.errors[mark:];report['expected_errors']+=c.errors[mark:];report['locked_star_rejected']=True
 expected_state=latest();expected_attrs=attributes(c.received);expected_power=power();c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=30);assert c.wait(1004);c.received.clear();state_cursor=bag_cursor=0;state_values=None;bag.clear();c.enter();c.drain(1)
 assert latest()==expected_state;restored=attributes(c.received)
 for key in expected_attrs:
  if key in range(2,18):assert restored[key]==expected_attrs[key],('reentry attributes',key,expected_attrs[key],restored.get(key))
 assert power()==expected_power;report['reentry_power']=expected_power;report['reentry_state']=latest();report['reentry_attributes']=restored;report['normal_save_reentry']=True
 if a.combat_effects:
  assert a.all_slots and a.target_level==30 and a.class_id in (1,6)
  from probe_effects import run
  report['combat_effects']=run(c,lambda slot,seal:ack(struct.pack('<Hii',259,slot,seal),slot),a.class_id)
 report['unexplained_errors']=list((collections.Counter(c.errors)-collections.Counter(report['expected_errors'])).elements());assert not report['unexplained_errors'],report['unexplained_errors']
 report['success']=True
except Exception as exc:report.update(error=str(exc),traceback=traceback.format_exc())
finally:
 if c:
  if a.combat_effects and report.get('normal_save_reentry') and not report['success']:
   # Retain this owned fixture for an effects-only retry. Its validated ranks
   # need not be recreated after a fixture error; credentials remain in DB.
   try:
    c.game.send(struct.pack('<HI',10,c.role));c.wait(1009,seconds=30);c.wait(1004)
   except Exception:pass
   if c.game:
    try:c.game.s.close()
    except OSError:pass
    c.game=None
   if c.account:
    try:c.account.close()
    except OSError:pass
    c.account=None
   report['retained_owned_role_on_effect_failure']=True
  else:c.close()
 secrets.token_hex=original;a.output.write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report))
raise SystemExit(0 if report['success'] else 1)
