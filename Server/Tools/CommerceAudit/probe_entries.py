"""Short owned-role, read-only WS commerce entry probe. Never sends buy/sell/list."""
from pathlib import Path
import sys,json,struct,secrets,time,argparse
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked
from probe_ws_basics import balances
ap=argparse.ArgumentParser();ap.add_argument('--output',type=Path,required=True);a=ap.parse_args();c=None
r={'probe_completed':False,'read_only_business_requests':True,'owned_roles_only':True,'gui_verified':False,'requests':[]}
original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
try:
 c=Tracked(6);r['role']=c.role;r['balances_before']=balances(c)
 for label,packet,expected in [('stall_prepare',struct.pack('<H',103),[156]),('p_shop_catalog',struct.pack('<HI',599,0),[658]),('gmm_login',struct.pack('<HB',614,1),[676]),('gmm_search',struct.pack('<HI',615,0),[677]),('gmm_own_list',struct.pack('<H',621),[677])]:
  at=len(c.received);err=len(c.errors);c.game.send(packet);c.drain(.55);frames=c.received[at:];r['requests'].append({'entry':label,'request_id':struct.unpack_from('<H',packet)[0],'expected_reply_ids':expected,'observed_reply_ids':[k for k,p in frames],'expected_reply_seen':any(k in expected for k,p in frames),'errors':c.errors[err:]})
 r['balances_after']=balances(c);r['balances_unchanged']=r['balances_before']==r['balances_after'];at=len(c.received);c.game.send(struct.pack('<HII',19,c.role,0));r['connection_alive']=bool(c.wait(64,3,predicate=lambda p:struct.unpack_from('<I',p,2)[0]==c.role));r['probe_completed']=True
except BaseException as e:r['error']=str(e);raise
finally:
 if c:c.close()
 secrets.token_hex=original;a.output.write_text(json.dumps(r,indent=2),encoding='utf-8');print(json.dumps(r))
