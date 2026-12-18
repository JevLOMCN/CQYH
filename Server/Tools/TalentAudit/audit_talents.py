"""Reference-led talent audit and isolated seven-class data candidate; no live writes."""
from pathlib import Path
import sys,json,csv,hashlib
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import sync_basics as b
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
ref=Path('D:/TLCY/天龙传永/游戏数据/Database/System');runtime=Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting')
source=ref/'天赋属性.txt';raw=source.read_bytes();text=b.crypto.decode_text(raw)[0];talents={};flat=[]
for line in text.splitlines():
 r=line.split('\t');assert len(r)==21,len(r);slot=int(r[0]);cls=r[2]
 attrs={};
 for at in (3,6):
  increments=list(map(int,r[at+2].split(',')));assert len(increments)==31,(slot,cls,at,len(increments))
  total=0;values=[]
  for n in increments:total+=n;values.append(total)
  attrs[r[at]]=values
 seals=[{'id':i,'level':int(r[9+i*4]),'name':r[10+i*4],'buff':int(r[11+i*4]),'power':int(r[12+i*4])} for i in range(3)]
 row={'name':r[1],'attributes':attrs,'seals':seals};talents.setdefault(str(slot),{})[cls]=row
for slot,classes in talents.items():
 assert len(classes)==6,(slot,len(classes));classes['clsSorcerer']=json.loads(json.dumps(classes['clsMage']))
 for cls,row in classes.items():
  for level in range(31):flat.append({'slot':int(slot),'class':cls,'level':level,'attributes':{k:v[level] for k,v in row['attributes'].items()}})
conditions={}
for line in b.crypto.decode_text((ref/'天赋条件.txt').read_bytes())[0].splitlines():
 r=list(map(int,line.split('\t')));assert len(r)==7
 conditions.setdefault(str(r[0]),{})[str(r[1])]={'experience':r[2],'inject_item':r[3],'inject_count':r[4],'breakthrough_item':r[5],'breakthrough_count':r[6]}
quests=[]
for id in range(2041,2047):
 file=next((ref/'Quests').glob(str(id)+'-*'));q=json.loads(file.read_text(encoding='utf-8-sig'));quests.append(q)
nativequests={r['QuestID'] if 'QuestID' in r else r.get('QuestTempID'):r for r in b.load((runtime/'quest.txt').read_bytes())[2]}
aura=b.load((runtime/'aura.txt').read_bytes())[2];auraids={int(r['Index']) for r in aura if r.get('Index','').isdigit()}
auratemplates={int(r['TemplateID']) for r in aura if r.get('TemplateID','').isdigit()}
buffs=sorted({seal['buff'] for classes in talents.values() for row in classes.values() for seal in row['seals']})
items=set()
for name in ('item.txt','item_armor.txt'):items.update(int(r['ID']) for r in b.load((runtime/name).read_bytes())[2] if r.get('ID','').isdigit())
required=sorted({row[k] for table in conditions.values() for row in table.values() for k in ('inject_item','breakthrough_item') if row[k]})
reference_buffs={}
for id in buffs:
 files=list((ref/'技能数据'/'Buff数据').glob(str(id)+'-*'))
 assert len(files)==1,(id,len(files))
 reference_buffs[str(id)]={'source':str(files[0]),'definition':json.loads(files[0].read_text(encoding='utf-8-sig'))}
assert set(talents)=={'30','35','40','45','50','55'}
for slot in talents:
 assert set(conditions[slot])=={str(i) for i in range(1,30)},slot
 assert talents[slot]['clsMage']==talents[slot]['clsSorcerer'],slot
report={'reference_sha256':hashlib.sha256(raw).hexdigest(),'slots':sorted(map(int,talents)),'classes':7,'level_rows':len(flat),'buffs':buffs,'missing_native_aura_indices':sorted(set(buffs)-auraids),'required_items':required,'missing_native_items':sorted(set(required)-items),'activation_quests':quests,'native_activation_quests':{str(id):nativequests.get(str(id)) for id in range(2041,2047)},'sorcerer_policy':'clsMage data copy; independent role progression','injection_roll_probabilities':{'8':0.1,'6':0.9*0.3,'4':0.9*0.7*0.6,'2':0.9*0.7*0.4},'deployed':False,'live_verified':False}
report.update(missing_native_aura_templates=sorted(set(buffs)-auratemplates),reference_buff_count=len(reference_buffs),missing_unlock_items=sorted(set(range(140011,140017))-items))
for file,obj in [('talents-seven-classes.json',talents),('talent-conditions.json',conditions),('attribute-matrix.json',flat),('reference-buffs.json',reference_buffs),('audit.json',report)]:
 (out/file).write_text(json.dumps(obj,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps({k:report[k] for k in ('slots','classes','level_rows','missing_native_aura_indices','missing_native_items')},ensure_ascii=False))
