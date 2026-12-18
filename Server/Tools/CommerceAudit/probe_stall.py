"""Owned two-role WS stall transactions on a real eligible PHX cell."""
from pathlib import Path
import sys,json,struct,secrets,argparse,traceback
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked,gm,inventory
from probe_ws_basics import balances
ap=argparse.ArgumentParser();ap.add_argument('output',type=Path);ap.add_argument('--run-owned-transactions',action='store_true');a=ap.parse_args();assert a.run_owned_transactions
r={'success':False,'owned_disposable_roles_only':True,'gui_verified':False};actors=[]
original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
def send(c,p,reply=None):
 at=len(c.received);c.game.send(p);c.drain(1);frames=c.received[at:]
 if reply is not None:
  found=[p for k,p in frames if k==reply];assert found,('missing response',reply,[k for k,p in frames],c.errors[-3:]);return found[-1]
 return frames
def amount(c):return sum(x['dur'] for x in inventory(c.received) if x['template']==21001)
def jump(c,x,y):
 gm(c,f'jump 143 0 {round((x-131072+y)/1.4142)} {round((y-x+131072)/1.4142)}');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);assert c.scene==143
try:
 seller=Tracked(6);actors.append(seller);buyer=Tracked(6);actors.append(buyer);r['roles']=[c.role for c in actors]
 for c in actors:gm(c,'level 60')
 gm(buyer,'addmoney 1 20000000');gm(seller,'additem 21001 3');jump(seller,132416,69568);jump(buyer,132544,69568)
 foreign={o for c in actors for o in c.actors if o>>28==0}-{c.role for c in actors};assert not foreign,('foreign player near fixture',sorted(foreign))
 item=next(x for x in inventory(seller.received) if x['template']==21001);assert item['dur']>=3
 assert send(seller,struct.pack('<H',103),156)[6]==1
 send(seller,struct.pack('<HBBBHi',107,0,item['container'],item['slot'],3,5000000),157)
 send(seller,struct.pack('<HB',108,0),158)
 send(seller,struct.pack('<HBBBHi',107,0,item['container'],item['slot'],3,5000000),157)
 assert send(seller,struct.pack('<H',105),156)[6]==2
 p=send(buyer,struct.pack('<HI',111,seller.role),161);assert p[8]==1;slot,price,stamp=struct.unpack_from('<BIq',p,9);assert slot==0 and price==5000000
 before_s=balances(seller)[1];before_b=balances(buyer)[1];count_s=amount(seller);count_b=amount(buyer)
 send(buyer,struct.pack('<HIBHq',112,seller.role,slot,1,stamp+1));seller.drain(.3);assert balances(buyer)[1]==before_b and amount(buyer)==count_b
 send(buyer,struct.pack('<HIBHq',112,seller.role,slot,1,stamp),162);seller.drain(.5)
 assert balances(buyer)[1]==before_b-5000000 and balances(seller)[1]==before_s+4750000
 assert amount(buyer)==count_b+1 and amount(seller)==count_s-1
 p=send(buyer,struct.pack('<HI',111,seller.role),161);assert p[8]==1;assert struct.unpack_from('<I',p,22+15)[0]==2
 assert send(seller,struct.pack('<H',104),156)[6]==1;send(seller,struct.pack('<HB',108,0),158);assert send(seller,struct.pack('<H',106),156)[6]==0
 r.update(success=True,price=5000000,tax=250000,seller_net=4750000,partial_count=1,stale_stamp_rejected=True,removed_and_closed=True)
except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
finally:
 for c in reversed(actors):c.close()
 secrets.token_hex=original;a.output.write_text(json.dumps(r,indent=2),encoding='utf-8');print(json.dumps(r))
