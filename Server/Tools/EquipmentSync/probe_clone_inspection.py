"""Actual phantom equipment inspection then repeated normal summon; owned actors only."""
from pathlib import Path
import argparse,json,secrets,struct,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked,gm,inventory,wait_for_private_players
from probe_archer_mines import jump
from probe_archer_reactive import cast
from probe_services import records

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 r={'success':False,'owned_roles_only':True,'gui_verified':False,'cycles':[]};c=o=None
 original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
 def place(w):
  mark=len(w.received);gm(w,'jump sncs1')
  if w.scene!=174:
   assert any(k==41 for k,p in w.received[mark:]) or w.wait(41)
   w.actors.clear();w.npcs.clear();w.game.send(struct.pack('<HH',642,0));assert w.wait(39,15)
  assert w.scene==174;w.drain(.3)
 def equip(ident):
  gm(c,f'additem {ident} 1');i=next(x for x in inventory(c.received) if x['template']==ident and x['container']==1);c.game.send(struct.pack('<HBBBB',44,1,i['slot'],0,0));assert c.wait(129);c.drain(.2)
 def inspect(w,oid,expected):
  at=len(w.received);errors=len(w.errors);w.game.send(struct.pack('<HIIIII',20,oid,0,0,0,0));packet=w.wait(35,5,predicate=lambda p:struct.unpack_from('<I',p,4)[0]==oid);assert packet,('No phantom inspect equipment',oid,w.errors[errors:]);w.drain(.2)
  rows=records(packet,41);weapon=next(x for x in rows if x['slot']==0);assert weapon['template']==expected,(expected,weapon)
  events=w.received[at:];appearance=next(p for k,p in events if k==64 and struct.unpack_from('<I',p,2)[0]==oid)
  assert appearance[7]==6 and struct.unpack_from('<I',appearance,20)[0]==expected
  assert any(k==34 and struct.unpack_from('<I',p,4)[0]==oid for k,p in events)
  assert any(k==146 and struct.unpack_from('<I',p,2)[0]==oid for k,p in events)
  assert not w.errors[errors:]
  return {'equipment_count':len(rows),'weapon':weapon['template'],'class':appearance[7],'off_mount146':True,'attributes34':True}
 try:
  c=Tracked(6);o=Tracked(6);r['roles']=[c.role,o.role]
  for who in (c,o):gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp')
  place(c);place(o);jump(o,c.position[0]+96,c.position[1]);c.drain(.5);o.drain(.3);wait_for_private_players([c,o])
  equip(99900199);current=99900199
  for cycle in range(5):
   if cycle:c.drain(30.5);o.drain(.1)
   gm(c,'cd 0');gm(c,'fullmp');at=len(c.received);cast(c,3212,c.role,cycle+1);c.drain(.8);o.drain(.1)
   appeared=[p for k,p in c.received[at:] if k==60 and struct.unpack_from('<I',p,3)[0]>>28==2];assert len(appeared)==1,('No unique phantom spawn',cycle,c.errors[-4:]);spawn=appeared[0];oid=struct.unpack_from('<I',spawn,3)[0]
   assert spawn[17]==0,('Phantom spawned mounted',oid,spawn.hex())
   own=inspect(c,oid,current);observed=inspect(o,oid,current)
   if cycle==0:
    equip(69910017);inspect(c,oid,99900199);current=69910017
   c.game.send(struct.pack('<HII',19,oid,0));appearance=c.wait(64,3,predicate=lambda p:struct.unpack_from('<I',p,2)[0]==oid);assert appearance and appearance[7]==6;c.drain(.15)
   assert any(k==146 and struct.unpack_from('<I',p,2)[0]==oid for k,p in c.received[at:])
   r['cycles'].append({'cycle':cycle,'phantom':oid,'spawn_mount':0,'owner_inspection':own,'observer_inspection':observed,'appearance_requery_class':6,'snapshot_immutable':cycle==0})
   a.output.write_text(json.dumps(r,indent=2),encoding='utf-8');print(json.dumps(r['cycles'][-1]),flush=True)
  assert len({x['phantom'] for x in r['cycles']})==5
  assert not any(k==145 and struct.unpack_from('<I',p,2)[0] in {x['phantom'] for x in r['cycles']} for k,p in c.received)
  assert not c.errors and not o.errors;r['success']=True
 except BaseException as e:r['error']=str(e);raise
 finally:
  if o:o.close()
  if c:c.close()
  secrets.token_hex=original;a.output.write_text(json.dumps(r,indent=2),encoding='utf-8')
if __name__=='__main__':main()
