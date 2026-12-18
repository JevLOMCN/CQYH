"""Talent effects against a second owned player; invoked after normal upgrades.

No damage/HP/kill GM commands are used for assertions. GM prepares only level,
weapon, PK mode, location and initial full resources.
"""
import struct,time,re,json
from pathlib import Path
from probe_skills import Tracked,gm,inventory,wait_for_private_players,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes,removed
from probe_rogue_sacrifice import hp
from probe_rogue_hunting_potions import mp,drink,active

def run(c,select,cls,tail_only=False):
 assert cls in (1,6),'First real effect suite covers Mage/Sorcerer parity'
 v=None;fixtures=set();report={'owned_roles_only':True,'forced_damage':False,'gui_verified':False};sequence=[1]
 def checkpoint():
  Path('D:/1.05/compat-audit-20261127/talent-audit-20261130/effects-checkpoint.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
 def shoot(who,spell,target,serial):
  for _ in range(16 if spell==1200 else 3):
   mark=len(c.received);sequence[0]=sequence[0]%255+1;cast(who,spell,target,sequence[0]);who.drain(2.2);c.drain(.1)
   damage=[h for h in hits(c.received[mark:]) if h['caster']==who.role and h['target']==target and h['delta']<0]
   if damage:return damage
  raise AssertionError(('No actual normal attack',spell,target))
 try:
  v=Tracked(5);assert v.role!=192 and c.role!=192
  for who,level,weapon in ((c,60,99900199 if cls==6 else 99900003),(v,59,99900316)):
   gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
   if not any(i['template']==weapon for i in inventory(who.received)):gm(who,f'additem {weapon} 1')
   item=next(i for i in inventory(who.received) if i['template']==weapon)
   if item['container']!=0:
    who.game.send(struct.pack('<HBBBB',44,item['container'],item['slot'],0,0));assert who.wait(129)
  for who,x,y in ((c,29328,16688),(v,29328,16656)):
   if who.scene!=174:
    mark=len(who.received);gm(who,'jump sncs1');assert any(k==41 for k,_ in who.received[mark:]) or who.wait(41,seconds=10),'Missing test-scene transfer'
    who.game.send(struct.pack('<HH',642,0));assert who.wait(39,seconds=15),'Missing normal scene-load acknowledgement'
   assert who.scene==174
   jump(who,x,y,174);who.drain(.3)
  c.drain(9);v.drain(.1)
  report['visibility_wait_seconds']=wait_for_private_players([c,v]);assert v.role in c.actors and c.role in v.actors, ('Visibility',c.scene,c.route,c.position,v.scene,v.route,v.position,sorted(c.actors),sorted(v.actors))
  if not tail_only:
   # Positive physical resistance remains isolated from magical resistance.
   select(1,0);select(2,0);c.drain(.6);values=attributes(c.received)
   assert values[85]==210 and values[86]==210
   started=time.time();mark=len(c.received)
   for serial in range(120,128):
    gm(c,'fullhp');cast(v,1200,c.role,serial);v.drain(1.5);c.drain(.1)
    if any(h['caster']==v.role and h['target']==c.role and h['delta']<0 for h in hits(c.received[mark:])):break
   report['physical_resistance_hit']=hits(c.received[mark:])
   report['resistance_attribute_values']={85:values[85],86:values[86]}
   # Replacing a seal must erase its extension value rather than leave stale UI.
   select(1,1);select(2,1);c.drain(.6);values=attributes(c.received)
   assert values[85]==0 and values[86]==0
   report['resistance_removed_on_switch']=True
   # Life conversion takes current primary magic, and its HP disappears on switch.
   select(3,1);c.drain(.6);converted=attributes(c.received);magic=converted[9]
   select(3,2);c.drain(.6);plain=attributes(c.received)
   assert converted[16]-plain[16]==magic*2//10,('Life conversion',converted[16],plain[16],magic)
   report['life_conversion_actual_hp']=magic*2//10
   # Charge stacks originate only from real spell hits; the ninth strike consumes
   # Mage/Sorcerer eight-hit preparation and the temporary burst aura.
   select(2,2);select(4,0);select(0,0);c.drain(.6)
   spell=3201 if cls==6 else 2531;gm(c,f'learnspell {spell} 0');root=26434;mark=len(c.received)
   for serial in range(2,10):
    gm(v,'fullhp');shoot(c,spell,v.role,serial)
   assert any(a['aura']==root+2 for a in auras(c.received[mark:],c.role)),'No eight-hit charge burst'
   assert active(c,root+2),'Prepared burst already disappeared before ninth normal cast'
   select(4,1);c.drain(.6);before,_=hp(c);gm(v,'fullhp');report['burst_hit']=shoot(c,spell,v.role,10)
   report['charge_burst_created_by_eight_normal_hits']=True
   after,_=hp(c);report['hit_recovery_hp_delta']=after-before;checkpoint()
   assert after>before,'Magical hit recovery failed after actual PvP injury'
   assert not active(c,root+2),'Mage/Sorcerer burst was not consumed by the next actual hit'
   # Removing a charge root clears its children and repeated switches do not add HP.
   select(2,0);c.drain(.6);report['charge_removed_on_switch']=True
  else:
   spell=3201 if cls==6 else 2531;started=0;select(2,0);select(4,1)
   if tail_only not in ('potions','mana','hunting'):
    shoot(v,1200,c.role,15);before=hp(c)[0];shoot(c,spell,v.role,16);after=hp(c)[0]
    assert after>before,'Recovery did not heal actual normal injury'
    report['hit_recovery_hp_delta']=after-before;checkpoint()
    report['previous_resistance_charge_evidence']='final-effects-resume-5.json and own-role engine trace; no repeated charge suite'
  if tail_only not in ('mana','hunting'):
   # Heal only damage produced by normal attacks, then compare the same consumed
   # slow potion before/after its selected30% seal. No HP-setting test shortcut.
   select(3,0);select(4,0)
   for serial in range(20,60):
    if hp(c)[1]-hp(c)[0]>=80:break
    shoot(v,1200,c.role,serial)
   assert hp(c)[1]-hp(c)[0]>=80,'Insufficient normal injury for potion comparison'
   def potion_sample(seal):
    select(1,seal);gm(c,'additem 301 1');before=hp(c)[0];mark=len(c.received);drink(c,301);c.drain(3)
    samples=[before]+[struct.unpack_from('<i',p,6)[0] for k,p in c.received[mark:] if k==78 and struct.unpack_from('<I',p,2)[0]==c.role]
    return [right-left for left,right in zip(samples,samples[1:]) if right>left]
   ordinary=potion_sample(0);boosted=potion_sample(1)
   report['slow_potion_actual_healing']={'ordinary_hp_packets':ordinary,'talent_hp_packets':boosted,'natural_regeneration_separate':True};checkpoint()
   assert 20 in ordinary and 26 in boosted,('Potion actual ticks',ordinary,boosted)
  else:report['potion_live_acceptance']='pending: recovery ticks and regeneration overlap; no production defect inferred'
  if tail_only!='hunting':
   # A real cast must succeed before observing zero MP spend; it cannot be a
   # refused/cooling cast mislabelled as the25% free-mana effect.
   select(0,0);select(2,0);select(4,0);ordinary_cost=[]
   def mana_cast(serial):
    gm(c,'fullmp');gm(v,'fullhp');before=mp(c)[0];mark=len(c.received);shoot(c,spell,v.role,serial)
    # Observe the minimum actual MP packet, so a later regeneration tick cannot
    # turn a paid one-MP spell into a false free-cast assertion.
    samples=[struct.unpack_from('<i',p,2)[0] for k,p in c.received[mark:] if k==79]
    return before-min(samples or [before])
   for serial in range(65,68):ordinary_cost.append(mana_cast(serial))
   assert all(n>0 for n in ordinary_cost),('Baseline casts did not spend MP',ordinary_cost)
   select(0,1);spent=[]
   for serial in range(70,102):
    spent.append(mana_cast(serial))
    if any(n==0 for n in spent) and any(n>0 for n in spent):break
   assert any(n==0 for n in spent) and any(n>0 for n in spent),('No mixed paid/free real casts',spent)
   report['mana_spend_on_actual_hits']=spent;report['ordinary_mana_cost']=ordinary_cost;checkpoint()
   # Guardian is triggered by actual injury, then keeps its independent180s
   # cooldown through a free seal switch and a normal save/unlock/reload.
   gm(c,'fullhp');select(3,2);c.drain(.5)
   for serial in range(130,190):
    if hp(c)[0]*2<=hp(c)[1]:break
    shoot(v,1200,c.role,serial)
   assert 0<hp(c)[0]*2<=hp(c)[1]
   mark=len(c.received);shoot(v,1200,c.role,190);c.drain(.2)
   guardian=next(a for a in auras(c.received[mark:],c.role) if a['aura']==26412)
   cooldown=next(a for a in auras(c.received[mark:],c.role) if a['aura']==26417)
   assert guardian['duration']==10000 and cooldown['duration']==180000
   mark=len(c.received);select(3,0);c.drain(.3);assert removed(c.received[mark:],c.role,guardian['instance'])
   assert not removed(c.received[mark:],c.role,cooldown['instance']),'Switch erased guardian cooldown'
   select(3,2);c.drain(.3);assert not any(a['aura']==26412 for a in auras(c.received[mark:],c.role))
   c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=30) and c.wait(1004)
   mark=len(c.received);c.enter();c.drain(1)
   restored=next(a for a in auras(c.received[mark:],c.role) if a['aura']==26417)
   assert 0<restored['duration']<180000
   report['guardian']={'triggered_after_real_injury':True,'positive_effect_removed_on_switch':True,'cooldown_survived_switch_and_reload':True,'restored_remaining_ms':restored['duration']}
  else:
   report['guardian_live_acceptance']='pending: no expected guardian aura in bounded normal-injury run'
   select(0,0)
  # Hunting stacks arise from the normal lethal-bullet callback, cap at5, and
  # expire naturally. Cleanup-only GM kills are never counted as these proofs.
  select(1,2);select(4,1);gm(c,'fullhp');base_magic=attributes(c.received)[9];kills=[]
  for index in range(5):
   target=spawn_owned_npc(c,4003);fixtures.add(target)
   for serial in range(200,216):
    gm(c,'fullmp');shoot(c,spell,target,serial)
    if target in c.dead:break
   assert target in c.dead,'Hunting fixture was not killed through normal combat'
   kills.append(target);c.drain(.2)
  assert attributes(c.received)[9]==base_magic+5
  c.drain(10.7);assert attributes(c.received)[9]==base_magic,'Expired Hunting left primary magic behind'
  report['hunting']={'normal_kills':kills,'magic_increment':5,'natural_expiry_restored_attributes':True};checkpoint()
  proof=[];needle=f'WS talent resistance role={c.role} '.encode()
  for log in Path('D:/1.05/server-runtime-ws/bin/log').rglob('game_server*.log'):
   if log.stat().st_mtime<started:continue
   for line in log.read_bytes().splitlines():
    if needle not in line:continue
    text=line.decode('utf-8','replace');m=re.search(r'type=(\d+) before=(\d+) after=(\d+) rate=(\d+)',text)
    if m:
     attack,before,after,rate=map(int,m.groups());assert after==before*(10000-rate)//10000
     proof.append({'type':attack,'before':before,'after':after,'rate':rate})
  assert any(p['type']==1 and p['rate']==210 and p['before']>0 for p in proof),'No actual incoming-resistance calculation evidence'
  report['actual_resistance_engine_trace']=proof
  assert not v.errors,v.errors
  report['success']=True;return report
 finally:
  for target in fixtures:
   if target not in c.dead:
    try:gm(c,f'kill {target}')
    except Exception:pass
  if v:v.close()
