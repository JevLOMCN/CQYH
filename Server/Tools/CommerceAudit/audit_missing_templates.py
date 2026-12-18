from pathlib import Path
import sys,json
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import sync_basics as b,ws_settings_sync as c
root=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config')
keys=c.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
ids={'11000','140205','1500253','1500254','1500255','1510101','1510102'}
report={}
for name in ['item.txt','item_fast.txt','item_armor.txt','item_armor_fast.txt']:
 text,_,_=c.source_text((root/name).read_bytes(),keys)
 h,p,rows,e=b.load(text.encode('utf-8-sig'))
 print(name,len(rows),h[:6])
 report[name]=[r for r in rows if r.get('ID') in ids]
out=Path(sys.argv[1]);out.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
for name,rows in report.items():
 for r in rows:print(name,json.dumps({k:v for k,v in r.items() if v and v!='0'},ensure_ascii=False))
