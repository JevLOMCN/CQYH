"""Owned-role WS acceptance. Run only in the explicitly handed-over online window."""
from pathlib import Path
import sys,json,struct,secrets,argparse,traceback
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked,gm,inventory
from probe_ws_basics import balances
ap=argparse.ArgumentParser();ap.add_argument('output',type=Path);ap.add_argument('--run-owned-transactions',action='store_true');ap.add_argument('--gmm-only',action='store_true');a=ap.parse_args()
assert a.run_owned_transactions,'Explicit transaction switch required'
r={'success':False,'owned_disposable_roles_only':True,'gui_verified':False};actors=[]
original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
def send(c,p,reply=None,seconds=1):
 mark=len(c.received);c.game.send(p);c.drain(seconds);frames=c.received[mark:]
 if reply is not None:
  matches=[p for k,p in frames if k==reply]
  if not matches:
   delayed=c.wait(reply,seconds=5)
   if delayed is not None:matches=[delayed]
  assert matches,('missing reply',reply,[k for k,p in frames],c.errors[-3:]);return matches[-1]
 return frames
def money(c):return balances(c)
def inbox(c):
 p=send(c,struct.pack('<H',548),575);assert len(p)==6+108*struct.unpack_from('<H',p,4)[0]
 return [{'id':struct.unpack_from('<I',p,at)[0],'subject':p[at+47:at+108].split(b'\0')[0].decode('utf-8','replace')} for at in range(6,len(p),108)]
def claim(c,id):return send(c,struct.pack('<HIQ',551,0,id),579)
try:
 c=Tracked(6);actors.append(c);r['roles']=[c.role];gm(c,'level 60');gm(c,'addmoney 1 1000000');gm(c,'addmoney 3 1000000') if not a.gmm_only else None
 if not a.gmm_only:
  p=send(c,struct.pack('<HI',599,0),658);count=struct.unpack_from('<I',p,8)[0];assert len(p)==12+67*count
  rows=[{'id':struct.unpack_from('<I',p,at)[0],'quantity':struct.unpack_from('<I',p,at+4)[0],'price':struct.unpack_from('<I',p,at+15)[0]} for at in range(12,len(p),67)]
  r['catalog']=rows;sku=next(x for x in rows if x['id']==21001);before=money(c);n=sum(x['dur'] for x in inventory(c.received) if x['template']==sku['id'])
  request=struct.pack('<HII',600,sku['id'],2)+bytes(32);ack=send(c,request,659);assert struct.unpack_from('<II',ack,2)==(sku['id'],2)
  after=money(c);n2=sum(x['dur'] for x in inventory(c.received) if x['template']==sku['id']);assert before[3]-after[3]==sku['price']*2;assert n2-n==sku['quantity']*2
  r['mall_purchase']={'sku':sku,'units':2,'before':before,'after':after,'delivered':n2-n}
  before=money(c);expensive=next(x for x in rows if x['price']>before[3]);send(c,struct.pack('<HII',600,expensive['id'],1)+bytes(32));after=money(c)
  assert before==after;r['mall_insufficient_funds']=True
 else:
  gm(c,'additem 21001 2');r['mall_prior_evidence']='commerce-live.json: catalog, purchase delivery and insufficient funds already passed'
 send(c,struct.pack('<HB',614,1),676);p=send(c,struct.pack('<H',621),677);assert p[4]==2 and p[5]==0
 r['gmm_empty_own_list']=True;r['initial_mail']=inbox(c)
 item=next(x for x in inventory(c.received) if x['template']==21001);guid=item['guid_hex'];gold=money(c)[1]
 send(c,struct.pack('<HBBBI',618,item['container'],item['slot'],1,1000),514)
 p=send(c,struct.pack('<H',621),677);assert p[4]==2 and p[5]==1
 order=struct.unpack_from('<Q',p,6)[0];assert p[43:51].hex()==guid;assert money(c)[1]==gold-10000;assert not any(x['guid_hex']==guid for x in inventory(c.received))
 before_ids={m['id'] for m in inbox(c)};send(c,struct.pack('<HQ',619,order),514)
 new=[m for m in inbox(c) if m['id'] not in before_ids];assert len(new)==1
 claim(c,new[0]['id']);assert any(x['guid_hex']==guid for x in inventory(c.received));r['gmm_cancel_original_guid']=True
 item=next(x for x in inventory(c.received) if x['guid_hex']==guid);send(c,struct.pack('<HBBBI',618,item['container'],item['slot'],1,1000),514)
 p=send(c,struct.pack('<H',621),677);assert p[5]==1;order=struct.unpack_from('<Q',p,6)[0]
 buyers=[]
 for _ in range(2):
  b=Tracked(6);actors.append(b);buyers.append(b);r['roles'].append(b.role);gm(b,'level 60')
 b=buyers[0];before=money(b);send(b,struct.pack('<HQ',620,order));assert money(b)==before;assert send(c,struct.pack('<H',621),677)[5]==1
 for b in buyers:gm(b,'addmoney 3 10000')
 # Send both before draining either; MS's order reservation must serialize them.
 for b in buyers:b.game.send(struct.pack('<HQ',620,order))
 for b in buyers:b.drain(2)
 charged=[b for b in buyers if money(b)[3]==9000];assert len(charged)==1
 assert all(money(b)[3]==10000 for b in buyers if b not in charged)
 winner=charged[0];m=next(m for m in inbox(winner) if m['subject']==f'GMM item #{order}');claim(winner,m['id'])
 delivered=next(x for x in inventory(winner.received) if x['guid_hex']==guid);assert delivered['dur']==item['dur'];before=money(winner);send(winner,struct.pack('<HIQ',551,0,m['id']));assert money(winner)==before
 assert sum(x['guid_hex']==guid for x in inventory(winner.received))==1
 proceeds=next(m for m in inbox(c) if m['subject']==f'GMM proceeds #{order}');before=money(c)[3];claim(c,proceeds['id']);assert money(c)[3]-before==950
 send(c,struct.pack('<HIQ',551,0,proceeds['id']));assert money(c)[3]==before+950
 r['gmm_sale']={'order':order,'price':1000,'net':950,'tax':50,'original_guid':guid,'buyer':winner.role,'concurrent_buyers_one_winner':True,'repeat_claim_no_duplicate':True}
 expected=money(winner);winner.game.send(struct.pack('<HI',10,winner.role));assert winner.wait(1009,seconds=30);assert winner.wait(1004);winner.received.clear();winner.enter()
 assert money(winner)==expected;assert any(x['guid_hex']==guid for x in inventory(winner.received));r['save_reentry']=True
 r['success']=True
except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
finally:
 for c in reversed(actors):c.close()
 secrets.token_hex=original;a.output.write_text(json.dumps(r,indent=2),encoding='utf-8');print(json.dumps(r))
