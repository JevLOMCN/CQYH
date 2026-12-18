"""Real attacks, owned target, authoritative source trace and equipment/wallet-independent stats."""
from pathlib import Path
import argparse,json,re,secrets,struct,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked,gm,inventory,wait_for_private_players
from probe_archer_reactive import cast,hits
from probe_archer_mines import jump
from probe_rogue_core import attributes

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--output',type=Path,required=True);ap.add_argument('--log',type=Path,required=True);ap.add_argument('--classes',default='2,3,5,6');a=ap.parse_args()
 spec={2:(1530,4,12,89900002,40300101),3:(2041,5,14,99900070,40400101),5:(1200,1,6,99900100,69910016),6:(3200,2,8,99900199,69910017)}
 r={'success':False,'owned_roles_only':True,'gui_verified':False,'classes':[]};original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
 def place(c):
  mark=len(c.received);gm(c,'jump sncs1')
  if c.scene!=174:
   assert any(k==41 for k,p in c.received[mark:]) or c.wait(41)
   c.actors.clear();c.npcs.clear();c.game.send(struct.pack('<HH',642,0));assert c.wait(39,15)
  assert c.scene==174;c.drain(.5)
 try:
  for job in map(int,a.classes.split(',')):
   c=v=None;record={'class':job,'cases':[]};skill,source,attr,low,high=spec[job]
   try:
    c=Tracked(job);v=Tracked(0);record['roles']=[c.role,v.role]
    for who in (c,v):gm(who,'level 60');gm(who,'pk 3');gm(who,'fullhp');gm(who,'fullmp')
    place(c);place(v);jump(v,c.position[0]+(96 if job==3 else 32),c.position[1]);c.drain(1);v.drain(.2);wait_for_private_players([c,v])
    for ident in (low,high):
     gm(c,f'additem {ident} 1');item=next(i for i in inventory(c.received) if i['template']==ident and i['container']==1)
     c.game.send(struct.pack('<HBBBB',44,item['container'],item['slot'],0,0));assert c.wait(129);c.drain(.2)
     stats=attributes(c.received);beforelog=a.log.stat().st_size;at=len(c.received)
     for serial in range(1,9):
      cast(c,skill,v.role,serial);c.drain(1.5);v.drain(.05)
      good=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role and h['delta']<0]
      if good:break
     assert good,('No actual normal attack damage',job,ident,c.errors[-4:])
     raw=a.log.read_bytes()[beforelog:].decode('utf-8',errors='replace')
     traces=[]
     for match in re.finditer(r'EquipmentMainAttr role=(\d+) spell=(\d+) declared=(\d+) source=(\d+) min=(-?\d+) max=(-?\d+) attack=(-?\d+)',raw):
      role,spell,declared,actual,lo,hi,attack=map(int,match.groups())
      if role==c.role:traces.append({'spell':spell,'declared_type':declared,'source_type':actual,'min':lo,'max':hi,'attack':attack})
     assert traces,('Owned production source trace missing',job)
     assert all(t['source_type']==source and t['min']==stats[attr] and t['max']==stats[attr+1] for t in traces),(job,stats,traces)
     record['cases'].append({'weapon':ident,'primary_min':stats[attr],'primary_max':stats[attr+1],'physical':[stats.get(6),stats.get(7)],'magic':[stats.get(8),stats.get(9)],'stab':[stats.get(12),stats.get(13)],'archery':[stats.get(14),stats.get(15)],'source_traces':traces,'real_hp_hits':good})
     gm(v,'fullhp');gm(c,'fullmp')
    assert record['cases'][0]['primary_max']!=record['cases'][1]['primary_max'],'Two weapons did not change actual primary stat'
    if job==6:
     beforelog=a.log.stat().st_size;at=len(c.received);ownerstats=attributes(c.received)
     cast(c,3212,c.role,90);c.drain(.7);cast(c,3200,v.role,91);c.drain(4);v.drain(.1)
     raw=a.log.read_bytes()[beforelog:].decode('utf-8',errors='replace');clones=[]
     for match in re.finditer(r'EquipmentMainAttr role=(\d+) spell=(\d+) declared=(\d+) source=(\d+) min=(-?\d+) max=(-?\d+) attack=(-?\d+) owner=(\d+)',raw):
      role,spell,declared,actual,lo,hi,attack,owner=map(int,match.groups())
      if owner==c.role and role>>28==2:clones.append({'object':role,'spell':spell,'source':actual,'min':lo,'max':hi})
     assert clones,('No actual owned clone attack trace',c.errors[-4:])
     assert all(x['source']==2 and x['min']==ownerstats[8] and x['max']==ownerstats[9] for x in clones)
     cloneids={x['object'] for x in clones};clonehits=[h for h in hits(c.received[at:]) if h['caster'] in cloneids and h['target']==v.role and h['delta']<0]
     assert clonehits,'Clone primary source was traced but no real HP damage occurred'
     record['clone_equipment_magic_snapshot']={'owner_magic':[ownerstats[8],ownerstats[9]],'sources':clones,'real_hits':clonehits}
    record['success']=True;r['classes'].append(record);a.output.write_text(json.dumps(r,indent=2),encoding='utf-8');print(json.dumps(record),flush=True)
   finally:
    if v:v.close()
    if c:c.close()
  r['success']=True
 except BaseException as e:r['error']=str(e);raise
 finally:
  secrets.token_hex=original;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
if __name__=='__main__':main()
