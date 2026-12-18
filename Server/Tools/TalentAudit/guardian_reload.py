import struct
from probe_archer_reactive import auras

def run(c,select,cls):
 def remaining(frames):
  for k,p in reversed(frames):
   if k==120:
    for at in range(4,len(p),15):
     if struct.unpack_from('<H',p,at)[0]==26417:return struct.unpack_from('<I',p,at+7)[0]
  return None
 before=remaining(c.received);assert before is not None and 0<before<180000,('Missing saved cooldown snapshot WS120',before)
 select(3,0);mark=len(c.received);select(3,2);c.drain(.3);assert not any(a['aura']==26412 for a in auras(c.received[mark:],c.role))
 c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=30) and c.wait(1004);mark=len(c.received);c.enter();c.drain(.3);after=remaining(c.received[mark:]);assert after is not None and 0<after<=before
 return {'success':True,'role':c.role,'gui_verified':False,'snapshot_packet':120,'remaining_before':before,'remaining_after_save_reload':after,'free_switch_no_guardian_reset':True}
