from pathlib import Path
import sys,json,struct,socket,traceback,secrets
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked
from probe_ws_entry import sql
from probe_ws_entry import account_send,account_recv
from probe_ws_hud import ticket,connect
from probe_effects import run
out=Path(sys.argv[1]);role=int(sys.argv[2]);assert role!=192
rows=sql("SELECT u.UserName,u.Password FROM cqyh_name.user u JOIN cqyh_name.role r ON r.UserName=u.UserName WHERE r.RoleID=%d AND LEFT(u.UserName,7)='wsflow_'"%role).strip().splitlines();assert len(rows)==2
c=Tracked.__new__(Tracked);c.user,c.password=rows[1].split('\t');c.role=role;c.game=None;c.account=None;c.actors={};c.dead=set();c.npcs={};c.level=None;c.position=None;c.scene=None;c.route=None;c.received=[];c.errors=[]
r={'success':False,'role':role,'effects_only_resume':True,'gui_verified':False}
original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
try:
 c.account=socket.create_connection(('127.0.0.1',8001),timeout=15);account_send(c.account,1280,c.user+'/'+c.password+'/talent-resume');kind,_=account_recv(c.account);assert kind==1280
 c.game,_=connect(c.account,ticket(c.account));c.enter()
 def select(slot,seal):
  c.game.send(struct.pack('<Hii',259,slot,seal));p=c.wait(361);assert p is not None
 r['effects']=run(c,select,6,tail_only=sys.argv[3] if len(sys.argv)>3 else False);r['success']=True
except Exception as e:r.update(error=str(e),traceback=traceback.format_exc())
finally:
 if r['success']:c.close()
 else:
  if c.game:
   try:c.game.send(struct.pack('<HI',10,c.role));c.wait(1009,seconds=15)
   except Exception:pass
   c.game.s.close()
  if c.account:c.account.close()
 out.write_text(json.dumps(r,indent=2),encoding='utf-8');print(json.dumps(r))

