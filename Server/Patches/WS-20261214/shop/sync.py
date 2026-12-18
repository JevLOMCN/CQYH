from pathlib import Path
import sys,os,json,shutil,hashlib,subprocess,csv,struct,time,datetime
root=Path(__file__).parent
rt=Path('D:/1.05/releases/ws-release-20261201-v2/runtime')
conf=rt/'bin/commonconfig/setting/shop.txt'
cache=rt/'bin/cache/commonconfig/setting/shop.txt'
client=Path('D:/1.05/compat-audit-20261213/map-npc/client-export/config')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest().upper()
def dump(p,data):p.write_text(json.dumps(data,ensure_ascii=False,indent=2),'utf8')
def read(p):return json.loads(p.read_text('utf-8-sig'))
def closed():
 return b'mmogame' not in subprocess.check_output(['tasklist.exe','/FO','CSV','/NH']).lower()
def status():
 return json.loads(subprocess.check_output([sys.executable,'-B','ws_runtime.py','status','--runtime',str(rt)],cwd=rt))
def life(action):
 with (backup/(action+'.log')).open('ab') as out:
  subprocess.run([sys.executable,'-B','ws_runtime.py',action,'--runtime',str(rt),'--no-auto-clean-account'],cwd=rt,stdout=out,stderr=subprocess.STDOUT,check=True)
def sync(data):
 raw=data.decode('utf16');eol='\r\n' if '\r\n' in raw else '\n'
 rows=[x.split('\t') for x in raw.splitlines()]
 target=['104','107'];src=[x for x in rows if x[0]=='4']
 assert len(src)==24 and [int(x[1]) for x in src]==list(range(1,25))
 assert len({x[3] for x in src})==24 and all(x[6]=='MONEYTYPE_02' and int(x[7])>0 for x in src)
 out=[];seen=set()
 for x in rows:
  if x[0] not in target:out.append(x);continue
  if x[0] not in seen:
   seen.add(x[0]);out.extend([[x[0],r[1],x[2],*r[3:]] for r in src])
 assert seen==set(target)
 for shop in target:
  assert [(x[1],x[3:]) for x in out if x[0]==shop]==[(x[1],x[3:]) for x in src]
 assert [x for x in rows if x[0]not in target]==[x for x in out if x[0]not in target]
 assert (len(out)-2)*112+12<65535
 return (eol.join('\t'.join(x) for x in out)+(eol if raw.endswith('\n') else '')).encode('utf16'),src
handoff=read(root.parent/'attr-menu/CURRENT_RUNTIME_HANDOFF.json')
ref=next(x for x in handoff['files'] if x['target']==str(conf))
assert sha(conf)==ref['sha256']
candidate=root/'shop.txt'
out,src=sync(conf.read_bytes())
assert sync(out)[0]==out
candidate.write_bytes(out)
names={x[0]:x[1] for x in (r.split('\t') for r in (client/'item.txt').read_text('utf16').splitlines()) if len(x)>1}
with (root/'随身商店.csv').open('w',encoding='utf-8-sig',newline='') as f:
 w=csv.writer(f);w.writerow(['序号','物品ID','名称','数量','金币价格'])
 for x in src:w.writerow([x[1],x[3],names[x[3]],x[5],x[7]])
print(len(src),len(out),sha(candidate),closed(),flush=True)
def cache_rows():
 b=cache.read_bytes()
 return [struct.unpack_from('<II64s11i',b,i) for i in range(196,len(b),152)]
old=cache_rows();assert len(old)==431 and len([x for x in old if x[0]==4])==24
if '--install' not in sys.argv:sys.exit()
assert closed() and status()['ready']
backup=root/('before-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S'));backup.mkdir()
shutil.copy2(conf,backup/'shop.txt')
assert sha(backup/'shop.txt')==ref['sha256'] and closed()
def replace(p):
 temp=conf.with_name('shop.txt.'+backup.name)
 assert not temp.exists()
 shutil.copy2(p,temp);assert sha(p)==sha(temp)
 os.replace(temp,conf)
life('stop')
def quiet():
 s=status();return not s['account']['running'] and not any(x['running'] for x in s['game']['processes'].values()) and not any(s['ports'].values())
assert quiet()
try:
 assert sha(conf)==ref['sha256'] and closed()
 replace(candidate)
 life('start')
 st=status();assert st['ready'] and sha(conf)==sha(candidate)
 actual=cache_rows()
 assert len(actual)==475
 assert [r for r in old if r[0] not in (104,107)]==[r for r in actual if r[0] not in (104,107)]
 for sid in (104,107):
  assert [(x[1],x[3:]) for x in actual if x[0]==sid]==[(x[1],x[3:]) for x in actual if x[0]==4]
except BaseException:
 if not quiet():life('stop')
 assert quiet()
 if sha(conf)==sha(candidate):replace(backup/'shop.txt')
 life('start')
 raise
ref.update(sha256=sha(conf),candidate=str(candidate),backup=str(backup/'shop.txt'),before_sha256=sha(backup/'shop.txt'))
handoff.update(version='20261214-portable-pharmacy')
dump(root/'CURRENT_RUNTIME_HANDOFF.json',handoff)
result=dict(ready=True,game=st['game']['processes']['gameserver']['pid'],gate=st['game']['processes']['gateserver']['pid'],files=[ref],shops=[104,107],source=4,items=24,other_rows_unchanged=427,gui_verified=False)
dump(root/'deployment.json',result);print(result)

