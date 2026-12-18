"""Owned-role equip/unequip/reentry fixed attributes against deployed client data."""
from pathlib import Path
import argparse,json,secrets,struct,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'ClassSkillAudit'))
from probe_skills import Tracked,gm,inventory
from probe_rogue_core import attributes
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import sync_basics as basic
ROOT=Path(r'D:\1.05\server-runtime-ws\bin\commonconfig\setting')
CLASSES={2:'clsRogue',3:'clsArcher',5:'clsSpear',6:'clsSorcerer'}
FIELDS={'PhyDef':2,'MaxPhyDef':3,'MagDef':4,'MaxMagDef':5,'PhyAtk':6,'MaxPhyAtk':7,'MagAtk':8,'MaxMagAtk':9,'TaoAtk':10,'MaxTaoAtk':11,'StabAtk':12,'MaxStabAtk':13,'ArcheryAtk':14,'MaxArcheryAtk':15,'MaxHp':16,'MaxMp':17,'Accurate':20,'Agility':21,'MagDodge':22,'AtkSpeed':36}
SLOTS={'ITEMSUBTYPE_EQUIP_WEAPON':0,'ITEMSUBTYPE_EQUIP_CHEST_ARMOR':1,'ITEMSUBTYPE_EQUIP_CLOAK':2,'ITEMSUBTYPE_EQUIP_HAT':3,'ITEMSUBTYPE_EQUIP_SHOULDER_ARMOR':4,'ITEMSUBTYPE_EQUIP_WRIST_ARMOR':5,'ITEMSUBTYPE_EQUIP_BELT':6,'ITEMSUBTYPE_EQUIP_SHOES':7,'ITEMSUBTYPE_EQUIP_NECKLACE':8,'ITEMSUBTYPE_EQUIP_RING':9,'ITEMSUBTYPE_EQUIP_BRACELET':11}
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--output',type=Path,required=True);ap.add_argument('--classes',default='2,3,5,6');ap.add_argument('--female',action='store_true');ap.add_argument('--extra',type=int);ap.add_argument('--only',type=int);a=ap.parse_args()
 rows=basic.load((ROOT/'item_armor.txt').read_bytes())[2];r={'success':False,'owned_roles_only':True,'gui_verified':False,'classes':[]}
 from probe_ws_entry import Game
 original_send=Game.send
 if a.female:
  def female_send(game,packet):
   if len(packet)==40 and struct.unpack_from('<H',packet,0)[0]==1002:packet=bytearray(packet);packet[34]=2
   return original_send(game,packet)
  Game.send=female_send
 original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
 def number(row,f):return int(row.get(f) or 0)
 def items(c):return inventory(c.received)
 def free(c):return next(s for s in range(64) if not any(i['container']==1 and i['slot']==s for i in items(c)))
 def swap(c,con,slot,dcon,dslot):
  at=len(c.errors);c.game.send(struct.pack('<HBBBB',44,con,slot,dcon,dslot));assert c.wait(129),('No swap',con,slot,dcon,dslot,c.errors[at:]);c.drain(1);assert not c.errors[at:]
 try:
  for job in map(int,a.classes.split(',')):
   c=None;entry={'class':job,'samples':[]}
   try:
    c=Tracked(job);entry['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
    for item in list(items(c)):
     if item['container']==0:swap(c,0,item['slot'],1,free(c))
    base=attributes(c.received)
    for subtype,slot in SLOTS.items():
     if a.only and not any(int(x['ID'])==a.only and x['SubType']==subtype for x in rows):continue
     candidates=[x for x in rows if x.get('RequireClass')==CLASSES[job] and x.get('SubType')==subtype and number(x,'RequireLevel')<=60 and number(x,'RequireGender') in (0,2 if a.female else 1) and not any(number(x,f) for f in ['RequireMaxPhyAtk','RequireMaxMagAtk','RequireMaxTaoAtk','RequireMaxStabAtk','RequireMaxArcheryAtk','WeatherAttrID','SpecialAttrID','RandomAttributeChance']) and any(number(x,f) for f in FIELDS) and 0<int(x['ID']) and int(x['ID'])!=99999119]
     if a.only:candidates=[x for x in candidates if int(x['ID'])==a.only]
     if a.extra and subtype=='ITEMSUBTYPE_EQUIP_CHEST_ARMOR':candidates=[x for x in candidates if int(x['ID'])==a.extra]
     if not candidates:
      entry.setdefault('skipped',[]).append({'subtype':subtype,'reason':'No nonrandom level60 representative; real damage and source validation separate'});continue
     row=min(candidates,key=lambda x:(number(x,'RequireLevel'),sum(abs(number(x,f)) for f in FIELDS),int(x['ID'])))
     ident=int(row['ID']);gm(c,f'additem {ident} 1');item=next(i for i in items(c) if i['template']==ident and i['container']==1);bag=item['slot'];guid=item['guid_hex']
     before=attributes(c.received);attribute_start=len(c.received);swap(c,1,bag,0,slot);after=attributes(c.received)
     delta={f:after.get(n,0)-before.get(n,0) for f,n in FIELDS.items()};expected={f:number(row,f) for f in FIELDS};assert delta==expected,('Actual equipped stats differ from client',job,ident,delta,expected,before,after,[(p[2],struct.unpack_from('<i',p,3)[0]) for k,p in c.received[attribute_start:] if k==77])
     current=next(i for i in items(c) if i['guid_hex']==guid);assert current['container']==0 and current['slot']==slot
     if subtype in ('ITEMSUBTYPE_EQUIP_WEAPON','ITEMSUBTYPE_EQUIP_CHEST_ARMOR'):
      c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30) and c.wait(1004);c.enter();saved=next(i for i in items(c) if i['guid_hex']==guid);assert saved['container']==0 and saved['slot']==slot
      restored=attributes(c.received);assert all(restored.get(n,0)==after.get(n,0) for n in FIELDS.values()),('Save/reentry stats changed',ident)
     swap(c,0,slot,1,bag);unequipped=attributes(c.received);assert all(unequipped.get(n,0)==before.get(n,0) for n in FIELDS.values()),('Unequip did not restore',ident)
     entry['samples'].append({'item':ident,'slot':slot,'subtype':subtype,'actual_delta':delta,'equip_unequip':True,'persistence':subtype in ('ITEMSUBTYPE_EQUIP_WEAPON','ITEMSUBTYPE_EQUIP_CHEST_ARMOR')})
     print(json.dumps({'class':job,'item':ident,'pass':True}),flush=True)
    assert not c.errors;entry['success']=True;r['classes'].append(entry);a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
   finally:
    if c:c.close()
  r['success']=True
 except BaseException as e:r['error']=str(e);raise
 finally:
  Game.send=original_send;secrets.token_hex=original;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
if __name__=='__main__':main()
