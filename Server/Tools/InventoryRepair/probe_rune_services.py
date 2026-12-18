"""Owned-account actual WS refinement previews, preset unlock/effects/save."""
from probe_weapon_soul_attributes import ItemsTracked
from probe_weapon_crafting import *
class RuneClient(ItemsTracked):
 def __init__(self,cls):self.book={};super().__init__(cls)
 def track(self,k,p):
  super().track(k,p)
  if k==18:
   for at in range(12,len(p),6):self.book[struct.unpack_from('<H',p,at)[0]]=p[at+4]
  elif k==101:self.book[struct.unpack_from('<H',p,2)[0]]=p[4]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--class-id',type=int,required=True);ap.add_argument('--output',type=Path,required=True);ap.add_argument('--window-confirmed',action='store_true');ap.add_argument('--pity-check',action='store_true');a=ap.parse_args();assert a.window_confirmed
 c=None;report={'success':False,'class':a.class_id,'owned_role_only':True,'gui_verified':False,'counter_override':False};original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
 try:
  c=RuneClient(a.class_id);report['role']=c.role;gm(c,'level 60');group=CLASSES.index(a.class_id);weapon=99900000+GROUPS[group][1];stone=21001+group;bound=stone+10
  def give(id,n,stack):
   while n:amount=min(n,stack);gm(c,f'additem {id} {amount}');n-=amount
  def amount(id):return sum(x['dur'] for x in c.items.values() if x['template']==id and x['container']==1)
  give(weapon,1,1);give(bound,1201,500);visit(c,6771,147);item=next(x for x in c.items.values() if x['template']==weapon);key=(item['container'],item['slot']);guid=item['guid_hex']
  def send(id,param=None,wanted=None):
   packet=struct.pack('<HBB',id,*key)+(struct.pack('<i',param) if id in (72,76) else bytes([param]) if id in (74,75) else b'');c.game.send(packet);return c.wait(wanted,5) if wanted else None
  for i in range(1200):c.game.send(struct.pack('<HBBi',70,*key,bound));assert c.wait(255,5)
  assert c.items[key]['groups'][0]['runes'].get('1')
  regular=table('rune.txt');runes={int(x['RuneID']):x for x in regular if x.get('RuneID','').isdigit()}
  def snapshot():return json.loads(json.dumps(c.items[key]['groups']))
  # Do not obtain success at zero funds or consume a candidate/material.
  if balances(c).get(1,0)<2000000:
   before=snapshot();e=len(c.errors);send(74,1);c.drain(.2)
   assert c.errors[e:] and snapshot()==before and not c.items[key]['preset_unlocked'];report['insufficient_unlock_error']=c.errors[-1];del c.errors[e:]
  give(stone,600 if a.pity_check else 20,500);gm(c,'addmoney 1 100000000');money=balances(c)[1];stones=amount(stone);before=snapshot();rolls=500 if a.pity_check else 1
  final_pair=None
  for i in range(rolls):
   ack=send(72,stone,264);assert ack is not None,('Missing advanced preview',i,c.errors[-3:]);assert len(ack)==16;final_pair=list(struct.unpack_from('<HH',ack,4));assert snapshot()==before,'Preview changed equipped data'
  assert amount(stone)==stones-rolls and balances(c)[1]==money-100000*rolls
  if a.pity_check:assert c.nodes[[268,269,270,271,272,275,276][a.class_id]]==0
  assert send(73,wanted=265)==bytes([9,1,1]);assert list(c.items[key]['groups'][0]['runes'].values())==final_pair
  report['advanced']={'rolls':rolls,'stones':rolls,'gold':100000*rolls,'preview_preserved_original':True,'confirmed_pair':final_pair}
  before=snapshot();money=balances(c)[1];stones=amount(stone);ack=send(76,stone,264);assert ack and snapshot()==before;pair=list(struct.unpack_from('<HH',ack,4));assert amount(stone)==stones-10 and balances(c)[1]==money-1000000
  assert send(77,wanted=265);assert list(c.items[key]['groups'][0]['runes'].values())==pair;report['replacement']={'stones':10,'gold':1000000,'confirmed_pair':pair}
  money=balances(c)[1];assert send(74,1,267);assert balances(c)[1]==money-2000000 and c.items[key]['preset_unlocked'];saved_first=snapshot()[0]
  ack=send(75,1,267);assert ack and struct.unpack_from('<H',ack,2)[0]==1 and c.items[key]['active_preset']==1
  assert not c.items[key]['groups'][1]['runes'] and c.items[key]['groups'][1]['wash']==0
  c.game.send(struct.pack('<HBBi',70,*key,bound));ack=c.wait(255,5);assert ack;assert c.items[key]['groups'][0]==saved_first and c.items[key]['groups'][1]['wash']==10000
  assert struct.unpack_from('<HH',ack,2)[0]==c.items[key]['groups'][1]['runes']['0'],'WS255 did not select active preset2'
  sets=snapshot();all_ids=[v for g in sets for v in g['runes'].values()];spells={int(runes[id]['SpellID']) for id in all_ids}
  for spell in spells:gm(c,f'forgetspell {spell}');gm(c,f'learnspell {spell} 0')
  def check_active():
   state=c.items[(0,0)];selected=state['groups'][state['active_preset']]['runes'];expected={int(runes[v]['SpellID']):int(runes[v]['RuneSlot']) for v in selected.values()}
   for spell in spells:assert c.book.get(spell,0)==expected.get(spell,0),('Inactive preset applied or active missing',spell,c.book.get(spell),expected)
  c.game.send(struct.pack('<HBBBB',44,*key,0,0));assert c.wait(129,5);c.drain(.15);key=(0,0);check_active()
  assert send(75,0,267);check_active();assert send(75,1,267);check_active()
  c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30);assert c.wait(1004,30);c.items.clear();c.book.clear();c.nodes.clear();c.enter();assert c.items[(0,0)]['guid_hex']==guid and c.items[(0,0)]['groups']==sets and c.items[(0,0)]['active_preset']==1;check_active()
  report.update(preset_unlock_gold=2000000,presets_saved=sets,active_preset_saved=1,only_selected_applies=True,normal_refinement_fixture=1200,success=True)
  assert not c.errors,c.errors[-5:]
 except BaseException as error:report['error']=repr(error);raise
 finally:
  if c:c.close()
  secrets.token_hex=original;a.output.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps({k:report[k] for k in ('success','class','role','error') if k in report},ensure_ascii=False))
if __name__=='__main__':main()
