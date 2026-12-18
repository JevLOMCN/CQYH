"""Collect complete BUFF references and explicit source consumers, without inventing missing mechanics."""
from pathlib import Path
import json,sys,re,subprocess,collections
out=Path(sys.argv[1]);direct=json.loads((out/'reference-buffs.json').read_text(encoding='utf-8'))
folder=Path('D:/TLCY/天龙传永/游戏数据/Database/System/技能数据/Buff数据');files={}
for file in folder.glob('*.txt'):
 match=re.match(r'(\d+)-',file.name)
 if match:files[int(match[1])]=file
queue=collections.deque(map(int,direct));seen={};edges=[];missing=[]
while queue:
 id=queue.popleft()
 if id in seen:continue
 if id not in files:missing.append(id);continue
 data=json.loads(files[id].read_text(encoding='utf-8-sig'));seen[id]=data
 for key,value in data.items():
  reference=key=='生效后接编号' or ('buff' in key.lower() and any(x in key for x in ('触发','后接','合成','特定','依存')) and (key.endswith('编号') or key.lower().endswith('buff') or key.endswith('列表')))
  if not reference:continue
  for target in (value if isinstance(value,list) else [value]):
   if not isinstance(target,int) or target<=0:continue
   edges.append({'from':id,'field':key,'to':target});queue.append(target)
 if id==26417:
  # buff.lua buff_add explicitly maps this state to six class guards.
  for target in range(26411,26417):edges.append({'from':id,'field':'buff.lua:buff_add class map','to':target});queue.append(target)
source=Path('D:/TLCY/天龙传永/天龙游戏服务器/游戏服务器/游戏服务器')
pattern=r'\b(?:'+'|'.join(map(str,sorted(seen)))+r')\b';hits=[]
for area in ['地图类','技能类','模板类']:
 if not (source/area).is_dir():continue
 p=subprocess.run(['rg','--json','-n',pattern,str(source/area),'-g','*.cs'],capture_output=True);assert p.returncode in (0,1)
 for line in p.stdout.decode('utf-8').splitlines():
  row=json.loads(line)
  if row['type']!='match':continue
  d=row['data'];hits.append({'file':d['path']['text'],'line':d['line_number'],'text':d['lines']['text'].strip(),'buff_ids':[int(x) for x in re.findall(pattern,d['lines']['text'])]})
report={'direct_count':len(direct),'transitive_count':len(seen),'additional_buff_ids':sorted(set(seen)-set(map(int,direct))),'edges':edges,'missing_definitions':sorted(set(missing)),'explicit_source_consumers':hits,'live_verified':False}
(out/'effect-dependencies.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');(out/'transitive-buffs.json').write_text(json.dumps(seen,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps({'direct':len(direct),'transitive':len(seen),'extra':len(report['additional_buff_ids']),'missing':report['missing_definitions'],'source_hits':len(hits)}))
