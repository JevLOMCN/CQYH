from build import *
import configparser
for p in (rt/'account').iterdir():cp(p,console/'BundledAccountServer'/p.name)
cp(cc/'bin/Release/net8.0-windows/win-x64/StormLib.dll',console/'StormLib.dll')
p=dst/'initialize_new_realm.py'
s=p.read_text('utf8').replace('cfg.write(f)','cfg.write(f,space_around_delimiters=False)').replace('18701,8810','18701,18702,8810,8909,8001')
save(p,s);cp(p,console/'NewRealm'/p.name)
for p in [p,*rt.glob('*.py'),*console.rglob('*.py')]:compile(p.read_bytes(),str(p),'exec')
for p in [rt/'bin/ws-compat.ini',rt/'bin/nameserver.ini',rt/'bin/nameserver/nameserver.ini']:
 c=configparser.ConfigParser();c.optionxform=str;c.read(p,encoding='utf-8-sig');print(p.name,c.sections())
prev=load(f.parent/'portable-pharmacy/CURRENT_RUNTIME_HANDOFF.json')
ok=0
for v in prev['files']:
 p=Path(v['target'])
 if p.is_relative_to(src):
  q=rt/p.relative_to(src)
  if not q.is_file() or sha(q)!=v['sha256'].upper():print('DIFF',q.relative_to(rt))
  else:ok+=1
print('verified',ok)
print('GS',sha(rt/'bin/gameserver/gameserver64.exe'))
print('shop',sha(rt/'bin/commonconfig/setting/shop.txt'))
for p in (rt/'bin').rglob('*'):
 if p.suffix.lower() not in ('.lua','.ini','.xml','.conf','.json','.cfg','.sql') or not p.is_file():continue
 raw=p.read_bytes()
 if b'__NEW_SECRET__' in raw:print('redacted',p.name)
 if re.search(rb'(?im)^\s*(?:insert into|replace into)\s+',raw) and p.suffix=='.sql':print('insert',p.name)
 for k,v in re.findall(rb"""(?i)(\w*(?:pwd|password|passwd|backendkey|secret|token))\s*[:=]\s*['"]?([^'"\s,;}<>]+)""",raw):
  if not v.startswith((b'__',b'nil',b'false')):print('review',p.relative_to(rt),k)

