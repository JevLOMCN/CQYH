"""Stage client-authoritative P-shop rows against actual runtime; never deploy."""
from pathlib import Path
import sys,json
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import sync_basics as b,ws_settings_sync as c
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True);setting=Path(r'D:/1.05/server-runtime-ws/bin/commonconfig/setting');client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config');keys=c.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
raw=(setting/'real_money_shop.txt').read_bytes();h,scope,rows,enc=b.load(raw);by={r['ItemID']:r for r in rows};source={};fast_extra=[];conflicts=[]
for name in ['real_money_shop.txt','real_money_shop_fast.txt']:
 text,_,_=c.source_text((client/name).read_bytes(),keys)
 for r in b.load(text.encode('utf-8-sig'))[2]:
  key=r['ItemID']
  if not key.isdigit() or int(key)==0:continue
  if key not in source:source[key]=r;fast_extra+=([key] if 'fast' in name else [])
  elif any((source[key].get(f) or '0')!=(r.get(f) or '0') for f in ['ItemCount','Page','Flag','CurrentPrice','OriginalPrice','RenQi']):conflicts.append(key)
known=set(str(i) for i in range(20))
for file in ['item.txt','item_armor.txt']:known.update(r['ID'] for r in b.load((setting/file).read_bytes())[2])
missing_templates=sorted(set(source)-known,key=int)
ref={}
for file in Path('D:/TLCY/天龙传永/游戏数据/Database/System/物品数据/珍宝商品').glob('*.txt'):
 r=json.loads(file.read_text(encoding='utf-8-sig'));ref[str(r['物品编号'])]=(r,str(file))
quarantined={key:{'reason':'missing item template','client':source.pop(key)} for key in missing_templates}
changed=[];added=[]
for key,new in source.items():
 if key not in by:
  if key not in ref:quarantined[key]={'reason':'client has no price or quantity; no reference price','client':new};continue
  r,path=ref[key]
  if r.get('买入绑定',0) or new.get('ForceBind','0') not in ('','0'):quarantined[key]={'reason':'forced binding needs separate delivery support','client':new};continue
  row={field:new.get(field,'') for field in h};row.update(ItemCount=str(r['单位数量']),CurrentPrice=str(r['商品现价']),OriginalPrice=str(r['商品原价']),RenQi=str(r.get('热销排名',0)))
  assert 0<int(row['ItemCount'])<=32767 and 0<int(row['CurrentPrice'])<=2000000000,key
  rows.append(row);by[key]=row;added.append({'item':key,'price_source':path,'price':row['CurrentPrice']})
 old=by[key];diff={}
 for field in ['Page','Flag','ShowPos','ShowPic']:
  if field in h and field in new and old.get(field,'')!=new[field]:diff[field]={'before':old.get(field,''),'after':new[field]};old[field]=new[field]
 if diff:changed.append({'item':key,'fields':diff})
(out/'quarantined-shop-rows.json').write_text(json.dumps(quarantined,ensure_ascii=False,indent=2),encoding='utf-8')
candidate=b.dump((h,scope,rows,enc));(out/'real_money_shop.txt').write_bytes(candidate);report={'baseline':str(setting/'real_money_shop.txt'),'before':c.sha(raw),'after':c.sha(candidate),'client_rows':len(source),'server_rows':len(rows),'added':added,'changed':changed,'fast_only_added':fast_extra,'fast_overlap_conflicts_keep_normal':conflicts,'missing_item_templates':missing_templates,'legacy_server_rows_preserved':True};(out/'catalog-manifest.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps({'rows':len(rows),'added':len(added),'changed':len(changed),'fast_only':fast_extra,'fast_conflicts':conflicts}))
