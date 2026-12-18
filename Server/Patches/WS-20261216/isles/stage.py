from pathlib import Path
import sys,collections
root=Path(__file__).resolve().parents[4]
sys.path.insert(0,str(root/'Server/Tools/WorldServiceFix'))
from audit_world_services import table,scn
b=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig');s=b/'setting'
cl=Path('D:/1.05/compat-audit-20261215/startup')
def np(sd):return {int(x['TemplateID']):x for x in table(sd/'npc.txt') if x['TemplateID'].isdigit()}
n=np(s);c=np(cl)
def points(m):return scn(b/'scene'/m/(m+'.scn'))
maps=['MirPb06','MirDg28']
ids=lambda m:collections.Counter((i,p['ai']) for p in points(m) for i in p['templates'])
cf=Path('D:/1.05/compat-audit-20261213/v115-followup-unified/client-config-final/plain')
def lines(f):return f.read_bytes().decode('utf16' if f.read_bytes().startswith(b'\xff\xfe') else 'utf-8-sig').splitlines()
cfg=Path('D:/1.05/compat-audit-20261211/swven-settings-full/full-resource-export/config')

import hashlib,re,json
here=Path(__file__).resolve().parent
out=here/'runtime/bin/commonconfig/setting';out.mkdir(parents=True,exist_ok=True)
base=Path(sys.argv[1]) if len(sys.argv)>1 else here.parent/'runtime/bin/commonconfig/setting'
def source(name):
 f=base/name
 return f if f.exists() else s/name
class Grid:
 def __init__(self,file,key):
  self.file=file+'.txt';f=source(self.file)
  self.enc='utf16' if f.read_bytes().startswith(b'\xff\xfe') else 'utf-8-sig'
  self.data=f.read_bytes().decode(self.enc);self.sep='\r\n' if '\r\n' in self.data else '\n'
  self.rows=self.data.splitlines();self.h=self.rows[0].split('\t');self.key=key
  self.idx={l.split('\t')[self.h.index(key)]:i for i,l in enumerate(self.rows) if i>=3 and l}
 def edit(self,id,new,clone=None):
  id=str(id)
  if clone is not None:
   assert id not in self.idx,(self.file,id)
   self.idx[id]=len(self.rows);self.rows.append(self.rows[self.idx[str(clone)]])
  v=self.rows[self.idx[id]].split('\t')
  for k,val in {**new,self.key:id}.items():
   j=self.h.index(k)
   if j>=len(v):v.extend(['']*(j-len(v)+1))
   assert '\t' not in str(val) and '\n' not in str(val)
   v[j]=str(val)
  self.rows[self.idx[id]]='\t'.join(v)
 def save(self):
  (out/self.file).write_bytes((self.sep.join(self.rows)+(self.sep if self.data.endswith('\n') else '')).encode(self.enc))
ai=Grid('new_ai','AIID');npc=Grid('npc','TemplateID');var=Grid('spell_var','ID')
spells={q['SpellCommonAttribute.ID']:q for q in table(s/'spell.txt')}
# Authored data determines animation family; timings are reconstructed.
rotation={2760:(5191,),2761:(5194,),2763:(4033,4032),2765:(4033,4032),2769:(4038,),2770:(4038,),2794:(4316,),2795:(4317,),2797:(5191,),2798:(4330,4316),2480:(4337,)}
for i,ss in rotation.items():
 dist=768 if i in (2795,2480) else 256
 z=dict(AIDescription=c[i]['DisplayName'],PreferDistance=dist,ChaseThreshold=dist,ScanEnemyRange=1024,ScriptName='default')
 for j in range(1,5):
  k='NormalSpell'+str(j);sid=ss[j-1] if j<=len(ss) else 0;special=j<len(ss)
  if sid:
   assert str(sid) in spells
   if str(sid) not in var.idx:
    assert sid==5191
    var.edit(sid,dict(SpellName='镰蟹钳击'),4032)
  z.update({k:sid,k+'CDTime':(9000 if special else 2200) if sid else 0,k+'Chance':(3000 if special else 10000) if sid else 0,'SelfHpPercent'+str(j):10000 if sid else 0})
 ai.edit(i,z,None if i==2765 else 2765)
 d=dict(AIData=i,AIDataID=i,AttackRange=dist)
 if i==2480:d.update({k:c[i][k] for k in ['NameID','Index','DisplayName','AvatarTemplate','ClientTemplateID','Level']})
 npc.edit(i,d,2481 if i==2480 else None)
for i in (6233,6308,6775,6776,6621):npc.edit(i,dict(ShopID=c[i]['ShopID'],AIData=6135))
for g in [ai,npc,var]:g.save()
# Two spawn-local overrides point to unrelated AI 12.
import struct
p=b/'scene/MirPb06/MirPb06.scn';raw=bytearray(p.read_bytes())
for x in points('MirPb06'):
 if x['ai']==12 and x['templates']==[2797]:
  struct.pack_into('<i',raw,x['record_offset']+(28 if x['kind']=='group' else 44),0)
dest=out.parent/'scene/MirPb06/MirPb06.scn';dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(raw)
assert len(scn(dest))==len(points('MirPb06')) and not any(x['ai']==12 and 2797 in x['templates']for x in scn(dest))
q=Grid('quest','QuestTempID');weekly=next(x for x in table(cl/'quest.txt')if x['QuestTempID']=='10000237')
q.edit(10000237,{k:v.replace('6621,102','6621,104') for k,v in weekly.items() if k in q.h and not k.endswith('ScriptName')},10000238)
for i,rep in [(10000237,50),(10000238,10)]:
 q.edit(i,dict(StartNPCMap=104,AwardReputationType=19,AwardReputation=rep,**{k:''for k in q.h if k.endswith('ScriptName')}))
 j=q.idx[str(i)];q.rows[j]=q.rows[j].replace('6621,102','6621,104')
q.save()
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest().upper()
link='ws_quest_teleports.txt';bind='ws_quest_reward_bindings.txt'
(out/link).write_bytes(re.sub(b'ServerQuestSha256=[A-Fa-f0-9]{64}',b'ServerQuestSha256='+sha(out/'quest.txt').encode(),source(link).read_bytes()))
(out/bind).write_bytes(source(bind).read_bytes().rstrip()+b'\r\n10000237\t0\t0\t90407\r\n')
item=Grid('item','ID');clientitems={x['ID']:x for x in table(cl/'item.txt')}
for i in [755,756,757,2368,90407]:
 d={k:v for k,v in clientitems[str(i)].items()if k in item.h};d['Script']=''
 item.edit(i,d,720)
item.save()
aura=Grid('aura','TemplateID')
for q in table(cfg/'aura.txt'):
 if q['TemplateID'] in ('43341','43342','43343'):
  d={k:q[k] for k in ['Index','BuffName','Duration','Interval','EffectValue']};d['Group']=43341
  aura.edit(q['TemplateID'],d,2596)
aura.save()
drop=Grid('drop_npc_id','NpcTemplateID')
for i in (2794,2795,2798):
 assert drop.rows[drop.idx[str(i)]].split('\t')[7]=='0'
 drop.edit(i,dict(DropChance2=10000,DropGroupID2=90406,GroupName2='赤月结晶'))
drop.save()
shop=Grid('shop','ShopID')
for slot,(i,cost,rep) in enumerate([(755,50000,11),(756,100000,101),(757,200000,501),(2368,500000,1001)],1):
 row=dict(ShopID=6621,Index=slot,ShopName='原住民威名兑换',ItemID=i,ItemName=clientitems[str(i)]['Name'],ItemCount=1,CostItemID1='MONEYTYPE_02',CostValue1=cost,RequireForceID=19,Reputation=rep,MoneyType=-1,ShopTypeSell=1)
 shop.rows.append('\t'.join(str(row.get(k,''))for k in shop.h))
shop.save()
sys.path.insert(0,str(b.parents[1]))
import ws_quest_teleport_index as qi
qi.validate(b.parents[1]/'reference/quest.txt',out/'quest.txt',out/link)
for m in maps:print(m,len(points(m)))
(here/'manifest.json').write_text(json.dumps({str(f.relative_to(out.parent)):sha(f) for f in out.parent.rglob('*')if f.is_file()},indent=2))

