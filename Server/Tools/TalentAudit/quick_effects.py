"""Only the three previously unaccepted talent effects; normal owned actions."""
import struct,time,json,re
from pathlib import Path
from probe_skills import Tracked,gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,hits,auras
from probe_rogue_sacrifice import hp
from probe_rogue_core import attributes,removed
from probe_rogue_hunting_potions import drink,active

def run(c,select,cls):
 out=Path('D:/1.05/compat-audit-20261127/commerce-final-20261201');report={'success':False,'gui_verified':False,'role':c.role};v=None;fixtures=set();serial=0;started=time.time()
 prior=json.loads((out/'talent-checkpoint.json').read_text(encoding='utf-8')) if (out/'talent-checkpoint.json').exists() else {}
 potion_done=prior.get('role')==c.role and bool(prior.get('potion_exact'))
 if potion_done:report['potion_exact']=prior['potion_exact']
 def save(): (out/'talent-checkpoint.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
 def hit(who,target,spell):
  nonlocal serial
  for _ in range(6):
   serial=serial%255+1;mark=len(c.received);cast(who,spell,target,serial);who.drain(2.1);c.drain(.1)
   if any(h['caster']==who.role and h['target']==target and h['delta']<0 for h in hits(c.received[mark:])):return
  raise AssertionError(('No real hit',spell,target,hp(c),who.errors,c.errors,c.position,who.position))
 try:
  v=Tracked(5);report['attacker']=v.role
  for who,level,weapon in ((c,60,99900317),(v,60,99900316)):
   gm(who,f'level {level}');gm(who,'fullhp') if who is not c or not potion_done else None;gm(who,'fullmp');gm(who,'pk 3')
   if not any(i['template']==weapon for i in inventory(who.received)):gm(who,f'additem {weapon} 1')
   item=next(i for i in inventory(who.received) if i['template']==weapon)
   if item['container']!=0:who.game.send(struct.pack('<HBBBB',44,item['container'],item['slot'],0,0));assert who.wait(129)
   if who.scene!=174:
    mark=len(who.received);gm(who,'jump sncs1');assert any(k==41 for k,p in who.received[mark:]) or who.wait(41)
    who.game.send(struct.pack('<HH',642,0));assert who.wait(39)
  c.drain(1);v.drain(.1);wait_for_private_players([c,v]);assert v.role in c.actors and c.role in v.actors
  def choose(slot,seal):
   c.game.send(struct.pack('<Hii',259,slot,seal));p=c.wait(361,predicate=lambda p:struct.unpack_from('<i',p,2)[0]==slot);assert p and struct.unpack_from('<i',p,14)[0]==seal
  for slot in range(5):choose(slot,0)
  if not potion_done:
   for _ in range(24):
    if hp(c)[1]-hp(c)[0]>=100:break
    hit(v,c.role,1200)
   assert hp(c)[1]-hp(c)[0]>=100
   for seal in (0,1):
    choose(1,seal);gm(c,'additem 301 1');drink(c,301);c.drain(5)
   # Exact engine calculation is separate from natural regeneration packets.
   proof=[]
   for log in Path('D:/1.05/server-runtime-ws/bin/log').rglob('game_server*.log'):
    if log.stat().st_mtime<started:continue
    for line in log.read_text(encoding='utf-8',errors='replace').splitlines():
     if f'WS talent slow potion role={c.role} ' not in line:continue
     m=re.search(r'base=(\d+) talent_rate=(\d+) total=(\d+)',line)
     if m:proof.append(tuple(map(int,m.groups())))
   proof=[]
   for log in Path('D:/1.05/server-runtime-ws/bin/log').rglob('game_server*.log'):
    if log.stat().st_mtime<started:continue
    for line in log.read_text(encoding='utf-8',errors='replace').splitlines():
     if f'WS talent slow potion role={c.role} ' in line:
      m=re.search(r'base=(\d+) talent_rate=(\d+) total=(\d+)',line)
      if m:proof.append(tuple(map(int,m.groups())))
   baseline={b for b,r,t in proof if r==0 and t==b and b>0};boosted={b for b,r,t in proof if r==3000 and t==b*13//10 and b>0};assert baseline&boosted,proof
   report['potion_exact']=proof;save()
  try:
   choose(1,0);choose(3,2);mark=len(c.received)
   for _ in range(60):
    hit(v,c.role,1200)
    if active(c,26412):break
   all_auras=auras(c.received[mark:],c.role);guardian=next(a for a in all_auras if a['aura']==26412);cooldown=next(a for a in all_auras if a['aura']==26417)
   assert guardian['duration']==10000 and cooldown['duration']==180000
   choose(3,0);assert not active(c,26412) and active(c,26417)
   choose(3,2);assert not active(c,26412)
   c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=30) and c.wait(1004);mark=len(c.received);c.enter();c.drain(.6)
   restored=next(a for a in auras(c.received[mark:],c.role) if a['aura']==26417);assert 0<restored['duration']<180000
   report['guardian']={'duration':10000,'cooldown':180000,'switch_preserves_cooldown':True,'reload_remaining':restored['duration']};save()
  except Exception as exc:report['guardian_error']=str(exc);save()
  choose(3,0);choose(1,2);choose(4,0);gm(c,'fullhp');gm(c,'fullmp');gm(c,'learnspell 3201 0');base=attributes(c.received)[9]
  for _ in range(5):fixtures.add(spawn_owned_npc(c,4003))
  increments=[]
  for target in list(fixtures):
   for _ in range(8):
    hit(c,target,3201)
    if target in c.dead:break
   assert target in c.dead
   increments.append(attributes(c.received)[9]-base)
  report['hunting_increments']=increments;report['hunting_active']=active(c,26309);save();assert increments==[1,2,3,4,5],increments
  c.drain(10.5);assert attributes(c.received)[9]==base
  report['hunting_natural_rollback']=True;report['success']='guardian' in report;save();return report
 finally:
  save()
  for target in fixtures:
   if target not in c.dead:
    try:gm(c,f'kill {target}')
    except Exception:pass
  if v:v.close()
