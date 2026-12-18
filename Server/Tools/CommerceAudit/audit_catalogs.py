"""Read-only catalogue/reference metadata audit; no runtime mutations."""
from pathlib import Path
import sys,json,re,hashlib
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import sync_basics as basic,ws_settings_sync as crypto
REPO=Path(__file__).resolve().parents[3];OUT=Path(sys.argv[1]);OUT.mkdir(parents=True,exist_ok=True)
ref=Path('D:/TLCY/天龙传永/天龙游戏服务器/游戏服务器/游戏服务器/网络类')
names=['玩家准备摆摊','玩家开始摆摊','玩家收起摊位','玩家重整摊位','放入摊位物品','取回摊位物品','打开角色摊位','购买摊位物品','请求珍宝数据','购买珍宝商品','登录寄售平台','查询平台商品','查询指定商品','上架平台商品','下架寄售物品','购买平台物品','查询我的寄售','同步珍宝数据','同步寄售列表']
meta=[]
for name in names:
 p=ref/(name+'.cs');s=p.read_text(encoding='utf-8-sig');m=re.search(r'编号\s*=\s*(\d+),\s*长度\s*=\s*(\d+)',s);assert m,name;meta.append({'name':name,'id':int(m[1]),'length':int(m[2]),'path':str(p),'sha256':crypto.sha(p.read_bytes())})
runtime=Path(r'D:/1.05/server-runtime-ws/bin/commonconfig/setting');client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config')
keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
server_bytes=(runtime/'real_money_shop.txt').read_bytes();sh,sp,sr,se=basic.load(server_bytes);server={r['ItemID']:r for r in sr if r.get('ItemID','').isdigit()}
catalogs={}
for name in ['real_money_shop.txt','real_money_shop_fast.txt']:
 raw=(client/name).read_bytes();txt,_,_=crypto.source_text(raw,keys);h,p,rows,e=basic.load(txt.encode('utf-8-sig'));key='ItemID' if 'ItemID' in h else h[0];items={r[key]:r for r in rows if r.get(key,'').isdigit()};missing=sorted(set(items)-set(server),key=int);extra=sorted(set(server)-set(items),key=int);fields=[f for f in ['ItemCount','Page','Flag','CurrentPrice','OriginalPrice','RenQi'] if f in h];different=[]
 for ident in set(server)&set(items):
  diff={f:{'server':server[ident].get(f,''),'client':items[ident].get(f,'')} for f in fields if (server[ident].get(f) or '0')!=(items[ident].get(f) or '0')}
  if diff:different.append({'id':ident,'fields':diff})
 catalogs[name]={'sha256':crypto.sha(raw),'columns':h,'count':len(items),'missing_server_ids':missing,'server_only_ids':extra,'different':different}
report={'read_only':True,'gui_verified':False,'reference_packets':meta,'server_catalog_sha256':crypto.sha(server_bytes),'server_catalog_count':len(server),'client_catalogs':catalogs,'tax_config':{'stall_per_10000':[500,1000,2000],'auction_per_10000':200,'auction_deposit_per_10000':1000,'reference_gmm_sale_rate':'5%','not_runtime_tax_acceptance':True}}
(OUT/'source-audit.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps({'server_count':len(server),'catalogs':{k:{'count':v['count'],'missing_count':len(v['missing_server_ids']),'different_count':len(v['different'])} for k,v in catalogs.items()}}))
