from pathlib import Path
import json,sys,csv,io
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import crypto
REF=Path('D:/TLCY/天龙传永/游戏数据/Database/System/技能数据')
roots=json.loads((BASE/'audit/roots.json').read_text(encoding='utf-8'))['roots']
for root in roots:
 if root['id'] in (3022,3108):
  print('ROOT',root['id']);print(json.dumps({k:v for k,v in root['client'].items() if v and ('Describe' in k or 'Name' in k or 'On' in k or 'Spell' in k and ('Type' in k or 'Class' in k))},ensure_ascii=True))
for path in (REF/'技能数据').glob('*'):
 if '3022' in path.name or '通灵' in path.name or '通天' in path.name:
  data=json.loads(path.read_text(encoding='utf-8-sig'))
  print('REFERENCE',path.name,json.dumps(data,ensure_ascii=True))
keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
for name in ('wushuang_skill_upgrade.txt','spell_progress.txt'):
 text,_,_=crypto.source_text((Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config')/name).read_bytes(),keys)
 rows=list(csv.DictReader(io.StringIO(text),delimiter='\t'))
 print('TABLE',name,json.dumps([r for r in rows if any(v in ('3108','3008') for v in r.values())],ensure_ascii=True))
