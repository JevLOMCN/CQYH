"""Real WS rejection of wrong job, wrong slot and new primary-stat requirements."""
from pathlib import Path
import argparse,json,secrets,struct,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked,gm,inventory
from probe_rogue_core import attributes

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--output',type=Path,required=True);a=ap.parse_args();r={'success':False,'owned_roles_only':True,'cases':[]};c=None
 original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
 try:
  for job,wrong,require in [(2,40400101,(99900056,13,37)),(3,40300101,(99900077,15,25)),(5,99900199,None),(6,99900100,None)]:
   c=Tracked(job);gm(c,'level 60')
   for item in list(inventory(c.received)):
    if item['container']==0:
     free=next(s for s in range(64) if not any(x['container']==1 and x['slot']==s for x in inventory(c.received)));c.game.send(struct.pack('<HBBBB',44,0,item['slot'],1,free));assert c.wait(129);c.drain(.2)
   cases=[(wrong,0,'wrong_class'),(99961001,14,'wrong_slot')]
   if require:
    ident,attr,threshold=require;assert attributes(c.received)[attr]<threshold;cases.append((ident,0,'insufficient_primary'))
   for ident,slot,reason in cases:
    gm(c,f'additem {ident} 1');item=next(x for x in inventory(c.received) if x['template']==ident and x['container']==1);before=attributes(c.received);at=len(c.errors);mark=len(c.received)
    c.game.send(struct.pack('<HBBBB',44,1,item['slot'],0,slot));c.drain(.7)
    assert c.errors[at:],('Missing authoritative rejection',job,ident,reason)
    assert not any(k==129 for k,p in c.received[mark:]),'Rejected equip emitted swap'
    assert attributes(c.received)==before,'Rejected equip changed attributes'
    saved=next(x for x in inventory(c.received) if x['guid_hex']==item['guid_hex']);assert saved['container']==1 and saved['slot']==item['slot']
    r['cases'].append({'class':job,'item':ident,'reason':reason,'errors':c.errors[at:],'inventory_unchanged':True,'attributes_unchanged':True});print(json.dumps(r['cases'][-1]),flush=True)
   c.close();c=None;a.output.write_text(json.dumps(r,indent=2))
  r['success']=True
 except BaseException as e:r['error']=str(e);raise
 finally:
  if c:c.close()
  secrets.token_hex=original;a.output.write_text(json.dumps(r,indent=2))
if __name__=='__main__':main()
