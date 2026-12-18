"""Real gem effects on owned roles, normal equip/remove and DB reentry."""
from probe_weapon_crafting import *
def attributes(c):return {p[2]:struct.unpack_from('<i',p,3)[0] for k,p in c.received if k==77}
class ItemsTracked(Tracked):
 def track(self,k,p):
  super().track(k,p)
  if k==129:
   a,b=(p[2],p[3]),(p[4],p[5]);left,right=self.items.pop(a,None),self.items.pop(b,None)
   for item,key in ((left,b),(right,a)):
    if item:item.update(container=key[0],slot=key[1]);self.items[key]=item
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--output',type=Path,required=True);ap.add_argument('--window-confirmed',action='store_true');a=ap.parse_args();assert a.window_confirmed
 result={'success':False,'owned_roles_only':True,'gui_verified':False,'samples':[]};original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
 try:
  for cls,weapon,soul,color,attr in [(2,99900055,10620,6,13),(3,99900076,10720,7,15),(0,99900022,10820,8,7)]:
   c=None
   try:
    c=ItemsTracked(cls);gm(c,'level 60')
    for id,n in [(weapon,1),(91115,60),(91116,100),(soul,1)]:gm(c,f'additem {id} {n}')
    visit(c,6772,147);item=next(x for x in c.items.values() if x['template']==weapon);key=(item['container'],item['slot']);guid=item['guid_hex']
    for hole in range(3):c.game.send(struct.pack('<HBB',95,*key));assert c.wait(269,5)
    c.game.send(struct.pack('<HBBii',96,*key,2,color));assert c.wait(269,5)
    def equip(on):
     c.game.send(struct.pack('<HBBBB',44,*key,0,0) if on else struct.pack('<HBBBB',44,0,0,*key));assert c.wait(129,5);c.drain(.15)
    equip(True);before=attributes(c)[attr];equip(False)
    gem=next(x for x in c.items.values() if x['template']==soul);c.game.send(struct.pack('<HBBBBB',68,*key,2,gem['container'],gem['slot']));assert c.wait(253,5);equip(True);after=attributes(c)[attr];assert after==before+1,(cls,attr,before,after)
    c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30);assert c.wait(1004,30);c.items.clear();c.nodes.clear();c.enter()
    saved=next(x for x in c.items.values() if x['guid_hex']==guid);assert saved['container']==0 and saved.get('souls',{}).get(2)==soul and attributes(c)[attr]==after
    equip(False);visit(c,6772,147);gm(c,'addmoney 1 500000');money=balances(c)[1];c.game.send(struct.pack('<HBBB',69,*key,2));assert c.wait(254,5);assert balances(c)[1]==money-500000;equip(True);assert attributes(c)[attr]==before
    assert not c.errors,c.errors[-5:];result['samples'].append({'role':c.role,'class':cls,'weapon':weapon,'soul':soul,'color':color,'attribute':attr,'before':before,'with_soul':after,'after_remove':attributes(c)[attr],'saved_reentry':True,'remove_gold':500000})
   finally:
    if c:c.close()
  result['success']=True
 except BaseException as error:result['error']=repr(error);raise
 finally:
  secrets.token_hex=original;a.output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps(result,ensure_ascii=False))
if __name__=='__main__':main()
