"""Local owned-role acceptance. Never reads or edits real player inventory."""
from pathlib import Path
import argparse,ast,json,secrets,struct,sys,time,csv,io
sys.path.insert(0,str(Path(__file__).resolve().parent))
from stage_weapon_crafting import GROUPS,CLASSES
RT=Path('D:/1.05/releases/ws-release-20261201-v2/runtime')
sys.path.insert(0,'D:/1.05/server-runtime-ws')
import probe_ws_entry as entry
entry.HOME=RT;entry.MYSQL=RT/'vendor/mysql-26.10.0-winx64/bin/mysql.exe'
from probe_ws_functional_chain import Client
from probe_ws_basics import gm,balances
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import ws_settings_sync as settings
ROOT=RT/'bin/commonconfig'
def table(name):
 t,e=settings.decode_text((ROOT/'setting'/name).read_bytes());return list(csv.DictReader(io.StringIO(t),delimiter='\t'))
env={'struct':struct,'ROOT':ROOT,'scenes':{r['ConfigName']:int(r['SceneID']) for r in table('scene.txt') if r.get('SceneID','').isdigit()}}
for file,names in [('probe_ws_sorcerer_stone.py',['u16','u32','records']),('probe_two_recovered_rewards.py',['command','npc_spawn','visit'])]:
 text=(Path('D:/1.05/compat-audit-20261127')/file).read_text(encoding='utf-8')
 text=text.replace('if bits&0x2000:at+=4',"if bits&0x2000:item['sockets']=u32(p,at);at+=4")
 text=text.replace('mask=u16(p,at+24);bits=u32(p,at+26);at+=34',"mask=u16(p,at+24);item['active_preset']=mask&255;item['preset_unlocked']=bool(mask&512);bits=u32(p,at+26);at+=34")
 text=text.replace('if bits&(0x4000<<i):at+=4',"if bits&(0x4000<<i):item.setdefault('souls',{})[i]=u32(p,at);at+=4")
 tree=ast.parse(text);nodes=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in names];assert len(nodes)==len(names)
 exec(compile(ast.Module(body=nodes,type_ignores=[]),file,'exec'),env)
records=env['records'];visit=env['visit']
class Tracked(Client):
 def __init__(self,cls):self.items={};self.nodes={};super().__init__('wc',class_id=cls)
 def track(self,k,p):
  super().track(k,p)
  if k in (17,35,128):
   for item in records(p,10 if k==17 else 41 if k==35 else 4):self.items[item['container'],item['slot']]=item
  elif k==130:self.items.pop((p[2],p[3]),None)
  elif k==297:self.nodes[struct.unpack_from('<H',p,4)[0]]=struct.unpack_from('<H',p,2)[0]
 def wait(self,wanted,seconds=8,predicate=lambda p:True):return super().wait(wanted,30 if wanted==1005 else seconds,predicate)
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--class-id',type=int,required=True);ap.add_argument('--output',type=Path,required=True);ap.add_argument('--window-confirmed',action='store_true');ap.add_argument('--counter-save-only',action='store_true');a=ap.parse_args();assert a.window_confirmed
 original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
 c=None;result={'success':False,'owned_role_only':True,'gui_verified':False,'counter_override':False,'class':a.class_id};started=time.monotonic()
 try:
  c=Tracked(a.class_id);result['role']=c.role;gm(c,'level 60')
  group=CLASSES.index(a.class_id);ids=[99900000+n for n in GROUPS[group]];stone=21001+group;bound=stone+10;flag=[12,13,14,15,16,19,20][a.class_id]
  def count(id):return sum(x['dur'] for x in c.items.values() if x['template']==id and x['container']==1)
  def give(id,n,stack):
   while n:amount=min(n,stack);gm(c,f'additem {id} {amount}');n-=amount
  if a.counter_save_only:
   give(ids[0],1,1);give(bound,1,1);visit(c,6771,147)
   weapon=next(x for x in c.items.values() if x['template']==ids[0]);key=(weapon['container'],weapon['slot'])
   c.game.send(struct.pack('<HBBi',70,*key,bound));assert c.wait(255,5) and c.nodes[flag]==1
   c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30);assert c.wait(1004,30);c.items.clear();c.nodes.clear();c.enter();assert c.nodes.get(flag)==1
   result.update(success=True,nonzero_counter_saved=1,seconds=time.monotonic()-started);return
  for id in ids:give(id,1,1)
  give(91115,1680,100);give(91116,1000,100)
  result['gem_npc']=visit(c,6772,147);crafted=[]
  for tier,id in enumerate(ids,1):
   weapon=next(x for x in c.items.values() if x['template']==id);key=(weapon['container'],weapon['slot']);guid=weapon['guid_hex'];begin=count(91115)
   for hole in range(3):
    c.game.send(struct.pack('<HBB',95,*key));assert c.wait(269,5),('No socket acknowledgement',id,hole,c.errors[-4:])
    assert c.items[key].get('sockets')==sum(2<<(8*j) for j in range(hole+1))
   assert begin-count(91115)==60*tier,(id,begin,count(91115))
   crafted.append({'template':id,'tier':tier,'guid':guid,'sockets':c.items[key]['sockets'],'consumed':60*tier})
  first=next(x for x in c.items.values() if x['template']==ids[0]);key=(first['container'],first['slot']);before=count(91116)
  c.game.send(struct.pack('<HBBii',96,*key,2,3));assert c.wait(269,5);assert c.items[key]['sockets']==0x030202 and before-count(91116)==15
  soul=next(r for r in table('soul.txt') if r.get('MatchSocket')=='3' and r.get('SoulLevel')=='1');soulid=int(soul['TemplateID']);give(soulid,1,1);gem=next(x for x in c.items.values() if x['template']==soulid)
  c.game.send(struct.pack('<HBBBBB',68,*key,2,gem['container'],gem['slot']));assert c.wait(253,5);assert c.items[key].get('souls',{}).get(2)==soulid
  result['socket_matrix']=crafted;result['third_hole_carve_and_soul']={'soul':soulid,'socket_word':c.items[key]['sockets']}
  result['rune_npc']=visit(c,6771,147);give(bound,2500,500)
  weapons=[next(x for x in c.items.values() if x['template']==id) for id in ids[:2]]
  for index,weapon in enumerate(weapons):
   k=(weapon['container'],weapon['slot'])
   for attempt in range(1,1201):
    c.game.send(struct.pack('<HBBi',70,*k,bound));assert c.wait(255,5),('Refine missing',index,attempt,c.errors[-3:])
    groupdata=c.items[k]['groups'][0];assert groupdata['wash']==attempt*10000
    if attempt==1199:assert not groupdata['runes'].get('1'),groupdata
   assert groupdata['runes'].get('1');assert c.nodes[flag]==1200*(index+1)
  if a.class_id in (2,3,5,6):
   c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30);assert c.wait(1004,30);c.items.clear();c.nodes.clear();c.enter()
   assert c.nodes.get(flag)==2400,'Nonzero backported-class node counter was not restored'
   result['nonzero_counter_saved']=2400;visit(c,6771,147)
  source_key=(weapons[0]['container'],weapons[0]['slot']);target_key=(weapons[1]['container'],weapons[1]['slot']);expected=c.items[source_key]['groups'][0]['runes'].copy()
  give(stone,3000,500);gm(c,'addmoney 1 20000000');money=balances(c)[1];before=count(stone)
  c.game.send(struct.pack('<HBBBB',71,*source_key,*target_key));assert c.wait(266,5),('No inherit ack',c.errors[-3:])
  assert not c.items[source_key]['groups'][0]['runes'] and c.items[target_key]['groups'][0]['runes']==expected
  assert before-count(stone)==3000 and money-balances(c)[1]==20000000
  for attempt in range(100):
   c.game.send(struct.pack('<HBBi',70,*source_key,bound));assert c.wait(255,5)
  assert c.nodes[flag]==0,'2500th normal refinement did not complete guarantee cycle'
  saved={x['guid_hex']:x for x in c.items.values() if x['template'] in ids};c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30);assert c.wait(1004,30);c.items.clear();c.nodes.clear();c.enter()
  restored={x['guid_hex']:x for x in c.items.values() if x['template'] in ids};assert restored==saved,'Saved crafted weapon data changed after reentry';assert c.nodes[flag]==0 and flag in c.nodes
  assert not c.errors,c.errors[-8:]
  result.update(success=True,normal_bound_washes=2500,unlock_on_attempt=1200,guarantee_reset_at=2500,transfer_stones=3000,transfer_gold=20000000,saved_reentry=True,seconds=time.monotonic()-started)
 except BaseException as error:result['error']=repr(error);raise
 finally:
  if c:c.close()
  secrets.token_hex=original;a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps({k:result[k] for k in ['success','class','role','error'] if k in result},ensure_ascii=False))
if __name__=='__main__':main()
