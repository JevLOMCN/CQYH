import sys,re,json,shutil,hashlib,os,collections
from pathlib import Path
f=Path(__file__).parent
dst=Path('D:/1.05/releases/ws-release-20261214-v1')
src=dst.parent/'ws-release-20261201-v2/runtime'
repo=Path('D:/1.05/1.05CQYH/CQYH')
cc=repo/'Server/Tools/RealmConsole/src/CqyhConsole'
rt=dst/'runtime'
console=dst/'开区管理控制台'
def cp(p,q):
 q.parent.mkdir(parents=True,exist_ok=True)
 assert p.is_file() and not p.is_symlink()
 shutil.copy2(p,q)
def save(p,s):
 p.parent.mkdir(parents=True,exist_ok=True);p.write_text(s,encoding='utf8')
def dump(p,v):save(p,json.dumps(v,ensure_ascii=False,indent=2))
def load(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def sha(p):
 with p.open('rb') as h:return hashlib.file_digest(h,'sha256').hexdigest().upper()
def schema():
 b=re.sub(rb' AUTO_INCREMENT=\d+',b'',(f/'ddl.sql').read_bytes())
 assert b.count(b'CREATE TABLE ')==24 and not re.search(rb'(?im)^(?:INSERT|REPLACE|DELETE|UPDATE|GRANT|CREATE USER|LOAD DATA)',b)
 b=re.sub(rb'(?im)^DROP TABLE IF EXISTS .*?\r?\n',b'',b)
 b+=b"\nUSE cqyh_name;\nINSERT INTO version(id,number) VALUES ('all',8);\n"
 (dst/'database/empty-schema.sql').write_bytes(b)
def init():
 s=(cc/'NewRealm/initialize_new_realm.py').read_text('utf-8-sig')
 s=s.replace("    if (RT/'database-imported.flag')",'''    if not ROOT.as_posix().isascii() or any(c.isspace() for c in ROOT.as_posix()):
        raise RuntimeError('Use an ASCII directory without spaces, such as D:/CQYH/ws-release-20261214-v1')
    if any((RT/x).exists() for x in ['mysql-admin.cnf','credentials.json','my.ini','private/appsettings.json']):
        raise RuntimeError('Prior configuration detected. Stop and check the directory.')
    for folder in ['logs','reports','private','bin/log','bin/cache']:(RT/folder).mkdir(parents=True,exist_ok=True)
    if (RT/'database-imported.flag')''')
 s=s.replace("    ipaddress.IPv4Address(public)","    address=ipaddress.IPv4Address(public)\n    if address.is_unspecified or address.is_multicast:raise ValueError('Invalid public IPv4')")
 s=s.replace("    write(ROOT/'http/list.txt'",'''    common=RT/'bin/globalconfig/commonconfig.lua'
    common.write_bytes(common.read_bytes().replace(b'__FRESH_GM__',secrets.token_hex(10).encode()))
    write(ROOT/'http/list.txt' ''').replace("'http/list.txt' ,","'http/list.txt',")
 s=s.replace('电信|local1|新服一区|{public}:18701|65280|0|',r'电信|local1|新服一区|{public}:18701|65280|0|\n\n[链接信息]\n客服中心=')
 s=s.replace('    DATA.mkdir(','''    if not (ROOT/'database/empty-schema.sql').is_file() or not (RT/'private/appsettings.template.json').is_file():
        raise RuntimeError('Missing database or account template')
    DATA.mkdir(''')
 s=s.replace("if port_used(33360):break","if proc.poll() is None and port_used(33360):break")
 s=s.replace("    finally:\n        args=", "    finally:\n        if proc.poll() is not None:raise RuntimeError('New MySQL exited, check logs')\n        args=")
 s=s.replace("        run(args+['shutdown'])","        run(args+['shutdown'])\n        proc.wait(timeout=90)")
 compile(s,'initialize_new_realm.py','exec')
 save(dst/'initialize_new_realm.py',s)
def stageconsole():
 schema();init()
 w=f/'ConsoleSource'
 shutil.copytree(cc,w,ignore=shutil.ignore_patterns('bin','obj','*.user','console.json','BundledAccountServer','__pycache__'))
 for p in (src/'account').iterdir():cp(p,w/'BundledAccountServer'/p.name)
 cp(dst/'database/empty-schema.sql',w/'NewRealm/empty-schema.sql')
 cp(dst/'initialize_new_realm.py',w/'NewRealm/initialize_new_realm.py')
 for n in ['server.ps1','control.py']:cp(src/n,w/'Templates'/n)
def clean(p,b):
 if p.name=='gmsecurityconfig.lua':
  pos=b.index(b'gmCmdList =')
  b=b'ServerConfig.GM_PWD = {\n nGMUserNum=0, gmUserList={}, nLDUserNum=0, LDUserList={}, nCRMNum=0, CRMList={}, IpWhiteList={},\n '+b[pos:]
 if p.name=='commonconfig.lua':
  b=re.sub(rb'(szSuperGMUserName\s*=\s*)"[^"]*"',rb'\1"__FRESH_GM__"',b)
  b=re.sub(rb"szAreaName\s*=\s*'[^']*'",'szAreaName = "新服一区"'.encode(),b)
 if p.name=='ws-compat.ini':
  b=re.sub(rb'(?m)^ListenAddress=[^\r\n]+',b'ListenAddress=0.0.0.0',b)
  b=re.sub(rb'(?m)^OpeningDate=[^\r\n]+',b'OpeningDate=2000-01-01',b)
 b=re.sub(rb'(?i)((?:sz\w*(?:Password|Pwd))\s*=\s*)"[^"\r\n]*"',rb'\1"__NEW_SECRET__"',b)
 b=re.sub(rb'(?im)^((?:BackendKey|Key|password)\s*=\s*)[^\r\n]+',rb'\1__NEW_SECRET__',b)
 return b
def stage():
 for r in ['logs','reports','bin/log','bin/cache','private']:(rt/r).mkdir(parents=True,exist_ok=True)
 (dst/'data/mysql').mkdir(parents=True,exist_ok=True)
 for p in src.iterdir():
  if p.suffix.lower() in ['.py','.ps1','.cmd'] or p.name=='launcher.json':cp(p,rt/p.name)
 for d in ['bin','reference','account','vendor']:
  for p in (src/d).rglob('*'):
   rel=p.relative_to(src);name=p.name.lower()
   if not p.is_file() or any(x.lower() in {'__pycache__','log','logs','cache','reports','audit','dropeditorbackups','my_sql','gmserver','0_问题汇总','1_数据文件表','99_2个地形文件重名'} for x in rel.parts):continue
   if d=='vendor':
    if not (rel.parts[2]=='share' or (rel.parts[2]=='bin' and (p.suffix.lower()=='.dll' or name in {'mysqld.exe','mysql.exe','mysqladmin.exe','mysqldump.exe'})) or (rel.parts[2:4]==('lib','plugin') and p.suffix.lower()=='.dll') or (len(rel.parts)==3 and ('license' in name or 'readme' in name))):continue
   if d=='bin' and ('.bak' in name or 'lockedbak' in name or '副本' in name or 'configbak' in name or '.orig-' in name or name.endswith('1.05new') or name in ('ws_warrior_attack_trace.enable','new-role-test-mode.flag','area_config.local.lua','auth-ticket.ini','gm命令文件.txt') or p.suffix.lower() in {'.bat','.cmd','.sh','.ps1','.pdb','.log','.xlsm','.xlsx','.xls','.sublime-project','.zip','.dmp','.exp','.lib','.obj','.ilk'}):continue
   q=rt/rel
   if d=='bin' and p.suffix.lower() in ['.lua','.ini']:
    q.parent.mkdir(exist_ok=True,parents=True);q.write_bytes(clean(p,p.read_bytes()))
   else:cp(p,q)
 print('runtime copied',flush=True)
 app=load(src/'private/appsettings.json')
 assert len(app['Servers'])==1 and app['Servers'][0]['Id']=='local1'
 for srv in app['Servers']:
  srv.update(Name='新服一区',Region='电信',ConnectionString='Server=127.0.0.1;Port=33360;Database=cqyh_name;User ID=cqyh_local;Password=__DB_PASSWORD__;SslMode=Preferred',BackendKey='__BACKEND_KEY__',GameAuthConfigPath='__AUTH_CONFIG__',Endpoint='__PUBLIC_IP__:18701')
 dump(rt/'private/appsettings.template.json',app)
 layout=load(src/'runtime-layout.json')
 layout.update(account_exe='account/WsAccountServer.exe',account_config='private/appsettings.json',ws_endpoint='__PUBLIC_IP__:18701',ws_listen_address='0.0.0.0')
 dump(rt/'runtime-layout.json',layout)
 py=Path(sys.executable).parent
 for n in ['python.exe','python312.dll','python3.dll','vcruntime140_1.dll','vcruntime140.dll','LICENSE.txt']:cp(py/n,dst/'python'/n)
 for sub in ['Lib','DLLs']:
  for p in (py/sub).rglob('*'):
   if not p.is_file() or set(p.parts)&{'site-packages','__pycache__','test','tests','ensurepip','idlelib','tkinter','turtledemo'} or p.suffix in ('.pyc','.pdb','.lib') or p.name.startswith(('_tkinter','tk86','tcl86')):continue
   cp(p,dst/'python'/p.relative_to(py))
 save(dst/'python/python312._pth','.\nLib\nDLLs\n..\\runtime\n')
 print('python copied',flush=True)
if __name__=='__main__':
 if 'console' in sys.argv:stageconsole()
 if 'runtime' in sys.argv:stage()

