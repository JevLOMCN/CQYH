"""Owned-role WS extra slots: move, inspect, persistence and rollback."""
from pathlib import Path
import sys,struct,json,argparse,secrets
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked,gm,inventory
from probe_rogue_core import attributes
from probe_clone_inspection import records

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 result={'success':False,'gui_verified':False,'owned_roles_only':True,'slots':[]};c=None
 original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
 try:
  c=Tracked(6);result['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');assert any(k==15 and p[2]==16 for k,p in c.received),'WS equipment capacity must include slot15'
  for ident,slot in [(99961001,13),(99971007,14),(421,15)]:
   gm(c,f'additem {ident} 1');item=next(x for x in inventory(c.received) if x['template']==ident and x['container']==1);bag=item['slot'];guid=item['guid_hex'];at=len(c.errors)
   c.game.send(struct.pack('<HBB',45,1,bag) if ident==421 else struct.pack('<HBBBB',44,1,bag,0,slot));assert c.wait(129,5),('Missing swap',ident,c.errors[at:]);c.drain(.3)
   equipped=next(x for x in inventory(c.received) if x['guid_hex']==guid);assert equipped['container']==0 and equipped['slot']==slot,(ident,equipped)
   c.game.send(struct.pack('<HIIIII',20,c.role,0,0,0,0));packet=c.wait(35,5);assert packet,'No inspect35';items=records(packet,41);assert any(x['template']==ident and x['slot']==slot for x in items),(ident,items)
   equipped_stats=attributes(c.received)
   c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30) and c.wait(1004);c.enter();saved=next(x for x in inventory(c.received) if x['guid_hex']==guid);assert saved['container']==0 and saved['slot']==slot,(ident,saved)
   assert attributes(c.received)==equipped_stats,('Reentry attributes differ',ident,equipped_stats,attributes(c.received))
   c.game.send(struct.pack('<HBBBB',44,0,slot,1,bag));assert c.wait(129,5);c.drain(.3);back=next(x for x in inventory(c.received) if x['guid_hex']==guid);assert back['container']==1 and back['slot']==bag;assert not c.errors[at:]
   result['slots'].append({'item':ident,'slot':slot,'equip':True,'inspect35':True,'save_reentry':True,'unequip':True});a.output.write_text(json.dumps(result,indent=2));print(json.dumps(result['slots'][-1]),flush=True)
  result['success']=True
 except BaseException as e:result['error']=str(e);raise
 finally:
  if c:c.close()
  secrets.token_hex=original;a.output.write_text(json.dumps(result,indent=2))
if __name__=='__main__':main()
