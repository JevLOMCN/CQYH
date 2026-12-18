"""Read shipped3108 variables and acquisition hints; do not invent missing native rows."""
from pathlib import Path
import csv,io,json,hashlib,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import crypto
from native_config import read_table
CLIENT=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config');S=Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting')
keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
text,enc,kind=crypto.source_text((CLIENT/'spell_var.txt').read_bytes(),keys);allvars=list(csv.DictReader(io.StringIO(text),delimiter='\t'))
selected=[r for r in allvars if r.get('ID') in ('3108','3008','3003','3022')]
roots=json.loads((BASE/'audit/roots.json').read_text(encoding='utf-8'))['roots']
link={str(r['id']):{k:v for k,v in r['client'].items() if k in ('SpellCommonAttribute.StrengthenSpellID','SpellCommonAttribute.OnLearn','SpellCommonAttribute.OnEquip','ClientCommonAttribute.AbilityDescribe')} for r in roots if r['id'] in (3008,3108)}
native={}
for name in ('spell.txt','spell_var.txt'):
    h,rs,e=read_table(S/name);key='SpellCommonAttribute.ID' if name=='spell.txt' else 'ID'
    native[name]=[dict(zip(h,r)) for r in rs if len(r)>h.index(key) and r[h.index(key)]=='3108']
result={'client_var_sha256':hashlib.sha256((CLIENT/'spell_var.txt').read_bytes()).hexdigest(),'client_encoding':enc,'client_kind':kind,'client_links':link,'client_variables':selected,'native3108':native,'gui_verified':False,'review_only':True}
(BASE/'audit/strengthened-summon.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps({'links':link,'3108_variables':[{k:v for k,v in r.items() if v} for r in selected if r.get('ID')=='3108'],'native_counts':{k:len(v) for k,v in native.items()}},ensure_ascii=True))
