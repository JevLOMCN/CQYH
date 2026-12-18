"""Normal WS acceptance, only after explicit window return and deployment.

Read-only bounded native traces quantify increments; all effect triggers are
normal owner casts or natural pet attacks. No forced RNG/pet level/HP/death.
"""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback,re
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import learn_book_owned,equip_owned_weapon_rune
from probe_spirit_area import Timed
from probe_skills import gm,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,auras
from probe_rogue_core import point_cast
from probe_archer_mines import jump
from probe_core import equip,mp,material,inventory
from probe_pet import enter_private

class EvidenceClient(Timed):
 def track(self,k,p):
  super().track(k,p)
  if k==97:
   event=self.effects[-1]
   for key in ('caster_xy','target_xy'):
    if isinstance(event.get(key),dict):event[key]=dict(event[key])
   event['target_positions']={key:dict(value) if isinstance(value,dict) else value for key,value in event['target_positions'].items()}

def relog(c):
 c.received.clear();c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004)
 c.actors.clear();c.npcs.clear();c.dead.clear();c.received.clear();c.errors.clear();c.enter();c.drain(1)
 if c.scene!=174:enter_private(c)
 jump(c,32592,3536)
def traces(log,offset,owner):
 data=log.read_bytes()[offset:].decode('utf-8',errors='replace')
 result=[]
 for line in data.splitlines():
  if 'taoist_domain phase=' not in line:continue
  fields=dict(re.findall(r'(phase|owner|actor|target|spell|serial|cast|effect|before|after|chance|roll)=([^\s]+)',line))
  if int(fields.get('owner',0))!=owner:continue
  result.append({k:(v if k=='phase' else int(v)) for k,v in fields.items()})
 return result
def main():
 p=argparse.ArgumentParser();p.add_argument('mode',choices=('tongtian','tongling','3108'));p.add_argument('output',type=Path);p.add_argument('--server-log',type=Path,required=True);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
 assert Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting/taoist_domain_runes.txt').is_file(),'Candidate not deployed'
 c=None;fixtures=set();r={'success':False,'gui_verified':False,'owned_roles_only':True,'rng_override':False,'mode':a.mode};offset=a.server_log.stat().st_size
 old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
 try:
  c=EvidenceClient();r['owner']=c.role;assert c.role!=192
  gm(c,'level '+('44' if a.mode=='3108' else '60'));gm(c,'fullhp');gm(c,'fullmp');enter_private(c);jump(c,32592,3536);equip(c,99900021);gm(c,'additem 40103 50');gm(c,'god 1')
  wait_for_private_players((c,),seconds=45)
  assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
  for sid in (3101,3022):
   if sid in c.book:gm(c,f'forgetspell {sid}')
  def new_target(template=5159):
   target=spawn_owned_npc(c,template);fixtures.add(target);c.area_targets=set(fixtures);return target
  def paid_summon(skill,serial):
   gm(c,'fullmp');before=(mp(c.received),material(c));point_cast(c,skill,*c.position,serial);c.drain(3)
   after=(mp(c.received),material(c));assert before[0]>after[0] and before[1]>after[1],'Summon did not pay normally'
   return {'skill':skill,'before':before,'after':after}
  if a.mode=='tongtian':
   for book,skill in ((33003,3003),(33008,3008),(33005,3005),(33016,3022)):learn_book_owned(c,book,skill)
   r['rune']=equip_owned_weapon_rune(c,3022,2);stages=[]
   for index,skill in enumerate((None,3003,3008)):
    if skill:paid_summon(skill,index+1)
    target=new_target();mark=len(c.effects);cut=a.server_log.stat().st_size;cast(c,3005,target,20+index);c.drain(3)
    hit=[h for h in c.effects[mark:] if h['caster']==c.role and h['target']==target and h['spell']==30052 and h['delta']<0];assert len(hit)==1
    current=traces(a.server_log,cut,c.role);extra=[x for x in current if x['phase']=='tongtian' and x['target']==target]
    assert bool(extra)==(index==2),'Both-family positive/negative gate failed'
    if extra:assert all(x['after']-x['before'] in (4,6,8,10) for x in extra)
    stages.append({'families':index,'hits':hit,'traces':extra})
   r['stages']=stages
   # The same gate must also cover actual Blood Devouring3010, not30101/30280.
   learn_book_owned(c,33010,3010);target=new_target();cut=a.server_log.stat().st_size;mark=len(c.effects);cast(c,3010,target,24);c.drain(3)
   r['blood_hits']=[h for h in c.effects[mark:] if h['caster']==c.role and h['target']==target and h['delta']<0]
   r['blood_traces']=[x for x in traces(a.server_log,cut,c.role) if x['phase']=='tongtian' and x['target']==target];assert r['blood_hits'] and r['blood_traces']
   relog(c);r['saved_rune']=dict(c.book[3022]);assert c.book[3022]['rune']==2
  elif a.mode=='3108':
   assert 3108 not in c.book,'3108 learned before45'
   learn_book_owned(c,33008,3008);paid_summon(3008,1)
   target=new_target();mark=len(c.effects)
   # Normal fire request selects the pet's combat target.
   learn_book_owned(c,33005,3005);cut=a.server_log.stat().st_size;cast(c,3005,target,25);c.drain(8)
   assert any(h['spell']==6048 and h['delta']<0 for h in c.effects[mark:]),'No baseline natural Beast hit'
   assert not any(x['phase']=='strengthen3108' for x in traces(a.server_log,cut,c.role))
   gm(c,'level 45');relog(c);r['book45']=dict(c.book.get(3108,{}));assert c.book.get(3108,{}).get('level')==3,'Normal45-level learning/progression failed'
   paid_summon(3008,3);target=new_target();cut=a.server_log.stat().st_size;mark=len(c.effects);cast(c,3005,target,26);c.drain(8)
   positive=[x for x in traces(a.server_log,cut,c.role) if x['phase']=='strengthen3108'];r['positive']=positive
   assert positive and all(x['after']-x['before']==4 for x in positive),'Minimal3108 actual damage increment missing'
   relog(c);r['saved_book']=dict(c.book[3108]);assert c.book[3108]['level']==3
   paid_summon(3008,4);gm(c,'forgetspell 3108');assert 3108 not in c.book
   target=new_target();cut=a.server_log.stat().st_size;mark=len(c.effects);cast(c,3005,target,27);c.drain(8)
   assert any(h['spell']==6048 and h['delta']<0 for h in c.effects[mark:])
   assert not any(x['phase']=='strengthen3108' for x in traces(a.server_log,cut,c.role)),'Removed3108 still enhances'
  else:
   for book,skill in ((33003,3003),(33004,3004),(33005,3005),(33016,3022)):learn_book_owned(c,book,skill)
   r['rune']=equip_owned_weapon_rune(c,3022,1);relog(c);r['casting_book']=dict(c.book[3003]);assert c.book[3022]['rune']==1
   paid_summon(3003,1);pet=next(o for o,n in c.npcs.items() if n.get('host')==c.role and n.get('template')==9290 and o in c.actors);r['pet']=pet
   c.game.send(struct.pack('<HII',19,pet,0));c.drain(1);r['pet_metadata']=dict(c.npcs[pet]);assert c.npcs[pet]['pet_level']>0
   # First unpoisoned control uses the same natural pet attack path.
   control=new_target();cut=a.server_log.stat().st_size;mark=len(c.effects);cast(c,3005,control,28);c.drain(6)
   assert any(h['caster']==pet and h['delta']<0 for h in c.effects[mark:]);assert not any(x['phase']=='tongling' for x in traces(a.server_log,cut,c.role))
   gm(c,'additem 40004 60');started=time.monotonic();mark=len(c.effects);group=[];poisoned=[];recv_mark=len(c.received)
   def powder():return sum(i['dur'] for i in inventory(c.received) if i['template']==40004)
   def living_npcs():return [o for o in fixtures if o not in c.dead and o in c.actors and o!=control]
   def ensure_poison(target):
    states=[s for s in auras(c.received[recv_mark:],target) if s['aura']==30040 and s['caster']==c.role]
    if states:return True
    gm(c,'fullmp');before=powder();cast(c,3004,target,30+len(poisoned));c.drain(1.5)
    states=[s for s in auras(c.received[recv_mark:],target) if s['aura']==30040 and s['caster']==c.role]
    if not states:
     cast(c,3400,target,40+len(poisoned));c.drain(1.5)
     states=[s for s in auras(c.received[recv_mark:],target) if s['aura']==30040 and s['caster']==c.role]
    if states and before>powder():
     poisoned.append(target);return True
    return False
   # summonnpc itself parks about two GRID_WIDTH from the caster. Move the
   # caster by one raw server grid between summons so two fixtures can share a
   # true Chebyshev-1 (3x3) neighborhood.
   sx,sy=130368,14144;grid=131072
   cluster=[]
   for step in range(4):
    gm(c,f'jump {sx+step*grid} {sy}');c.drain(.4)
    cluster.append(new_target())
   gm(c,f'jump {sx} {sy}');c.drain(.4)
   for target in cluster:ensure_poison(target)
   serial=70
   while time.monotonic()-started<240:
    alive=[o for o in cluster if o not in c.dead and o in c.actors] or living_npcs()
    while len(alive)<2:
     gm(c,f'jump {sx+len(fixtures)*grid} {sy}');c.drain(.3)
     alive.append(new_target());cluster.append(alive[-1]);alive=[o for o in cluster if o not in c.dead and o in c.actors]
    target=next((o for o in alive if ensure_poison(o)),alive[0])
    gm(c,'fullmp');cast(c,3005,target,serial);serial+=1;c.drain(1.2)
    events=[h for h in c.effects[mark:] if h['caster']==pet and h['delta']<0]
    for event in events:
     same=[h for h in events if abs(h['time']-event['time'])<.25]
     if len({h['target'] for h in same})>=2:group=same;break
    actual_now=traces(a.server_log,offset,c.role)
    fired=[x for x in actual_now if x['phase']=='area-fire' and x['before']>=2]
    proc=[x for x in actual_now if x['phase']=='area-roll' and x['roll']<x['chance']]
    if fired and proc and any(x['phase']=='tongling' for x in actual_now):break
   r['area_group']=group;r['poisoned']=poisoned;r['all_pet_effects']=[h for h in c.effects[mark:] if h['caster']==pet]
   actual=traces(a.server_log,offset,c.role);r['traces']=actual;r['area_rolls']=len([x for x in actual if x.get('phase')=='area-roll'])
   assert poisoned or any(x['phase']=='tongling' for x in actual),'Normal green poison missing'
   assert any(x['phase']=='tongling' and x['after']>x['before'] for x in actual),'Poisoned ordinary pet enhancement missing'
   assert any(x['phase']=='area-roll' and x['roll']<x['chance'] for x in actual),'No natural area proc within bounded window'
   assert any(x['phase']=='area-fire' and x['before']>=2 for x in actual),'Area fire did not hit two ordinary NPCs'
   assert group or any(x['phase']=='area-fire' and x['before']>=2 for x in actual),'No two real NPCs damaged by one natural3x3 event'
   relog(c);r['saved_rune']=dict(c.book[3022]);assert c.book[3022]['rune']==1
  c.game.send(struct.pack('<HI',1007,0x5831));assert c.wait(1010)
  ignore={'Game returned error 9473','Game returned error 1281','Game returned error 1297'}
  r['final_errors']=[e for e in c.errors if e not in ignore];assert not r['final_errors'],r['final_errors'];r['success']=True
 except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
 finally:
  if c:
   r['native_traces']=traces(a.server_log,offset,c.role)
   for obj in fixtures:
    if c.scene==174 and obj in c.actors and obj not in c.dead:
     try:gm(c,f'kill {obj}')
     except Exception:pass
   c.close()
  secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
 print(json.dumps({'success':r['success'],'error':r.get('error'),'output':str(a.output)}));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())
