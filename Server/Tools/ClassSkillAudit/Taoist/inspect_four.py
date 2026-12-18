"""Keep actual WS FourSymbols aura resources before choosing semantics."""
from pathlib import Path
import csv,io,json,hashlib,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import crypto
keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
source=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt')
txt,_,_=crypto.source_text(source.read_bytes(),keys)
rows=[r for r in csv.DictReader(io.StringIO(txt),delimiter='\t') if r.get('TemplateID','').startswith('3027')]
out={'client_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'rows':rows}
(BASE/'audit/four-client-auras.json').write_text(json.dumps(out,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps([{k:v for k,v in r.items() if k in ('TemplateID','Duration','Interval','Group','Type','SaveToDB','DisplayName') or 'Description' in k} for r in rows],ensure_ascii=True))
