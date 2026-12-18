from build import *
import zipfile
rel=Path('bin/commonconfig/setting/attribute.lua')
cp(src/rel,rt/rel)
assert sha(src/rel)==sha(rt/rel)
p=rt/'bin/globalconfig/dlconfig.lua'
p.write_bytes(re.sub(rb'(\bpassword\s*=\s*)"[^"]*"',rb'\1"__NEW_SECRET__"',p.read_bytes()))
for p in (rt/'bin/commonconfig/setting').rglob('*'):
 if p.is_file() and p.suffix.lower() in ['.lua','.ini']:assert p.read_bytes()==(src/p.relative_to(rt)).read_bytes(),p
for p in (rt/'account').iterdir():assert sha(p)==sha(console/'BundledAccountServer'/p.name)
for p in ['python/python.exe','python/DLLs/_socket.pyd','python/Lib/encodings/utf_8.py','runtime/reference/quest.txt','runtime/reference/GlobalMapsInfos.upk','runtime/bin/_GUARD/guardserver64_d.exe','runtime/bin/certserver/certserver64_d.exe','开区管理控制台/开区管理控制台.exe']:assert (dst/p).is_file(),p
assert not any((dst/'data/mysql').iterdir())
for n in ['my.ini','credentials.json','private/appsettings.json','mysql-admin.cnf','database-imported.flag','bin/globalconfig/area_config.local.lua','bin/loginserver/auth-ticket.ini','bin/new-role-test-mode.flag']:assert not (rt/n).exists()
save(dst/'01-初始化新区.cmd','''@echo off
setlocal
cd /d "%~dp0" || exit /b 1
chcp 65001 >nul
".\u005cpython\u005cpython.exe" -B -X utf8 ".\u005cinitialize_new_realm.py"
set "result=%errorlevel%"
pause
exit /b %result%
''')
save(dst/'先看这里.txt','''\ufeff无双 WS 全新开区版  2026-12-14 v1

仅交给服务器管理员。整包已含控制台。请保留原始 ZIP，勿覆盖旧区或放进网站目录。

1. 在空闲的 Windows x64 服务器上把整包解压到最终目录，例如 D:\\CQYH\\ws-release-20261214-v1。上级路径只用英文字母、数字、下划线和短横线，无空格。保留包内中文名称。请确认当前用户有写权限，系统有 Microsoft Visual C++ 2015–2022 x64 运行库。
2. 双击 01-初始化新区.cmd，输入玩家可访问的 IPv4，再输入开服日期 YYYY-MM-DD，回车默认服务器当天。此步骤只执行一次。程序会生成本机独立密钥、导入空表并停止临时 MySQL。看到 Initialization complete 再继续。
3. 打开 开区管理控制台\\开区管理控制台.exe，核对当前目录下的 runtime、区名、地址、开服日期和商业开关。确认配置后启动服务，查看各进程状态。也可用 runtime 下的启动、查看状态、关闭三个 CMD。请勿重复启动。
4. 将 http\\list.txt 中的客服中心填成正式网址。将这一份列表单独发布到网站，配置客户端登录器读取正式列表地址。原本机 127.0.0.1 的列表地址无法供外网玩家共用。整包不含客户端和网站服务。
5. 按需放行并映射玩家 TCP 8011、18701 和 18702。管理和数据库端口仅限本机，特别是 33360、8012、8810、8909 和 8001。程序不会自动调整防火墙。正式开放前请用外网客户端验收注册、登录、创角、进图、保存和重登。
6. 正式运行后定期做数据库备份，并安全保管 runtime 的私有配置和密钥。停服后再做整目录冷备份。初始化后路径已写入配置，请勿直接移动目录。

若出现 STOP，请记录提示并查看 runtime\\logs\\mysql-error.log。发现已有数据、配置或端口占用时会中止。请保留原目录排查，切勿删除旧区数据库。全新空区需要重试时，请先核对端口和进程，再用新的空目录重新解压。
''')
save(dst/'RELEASE_NOTES.zh-CN.md','''# 无双 WS 2026-12-14 v1

本包用于全新开区。保留当前部署版服务程序、玩法配置和 62 级上限，包含随身商店与普通药店同步的修改。控制台为 Windows x64 自包含 Release 构建。附带 Python 3.12、MySQL 和账号服务。

两个库共 24 张表，仅初始化版本标识 all = 8。新服默认电信、新服一区、local1。请在初始化后检查商业开关，默认开启。未迁移现区用户、角色、日志和本机密钥。未配置公网发布、正式客服地址或网站。

本次完成静态文件核对和脚本语法检查。未启动新区数据库、游戏进程或控制台。安装步骤见《先看这里.txt》。
''')
save(dst/'SERVER_COPY_LIST.txt','\ufeff将整个发布目录复制到目标机，保留目录结构和隐藏文件。仅向玩家发布初始化并配置后的 http/list.txt。控制台独立包供管理员单独更新，不能代替服务端。请勿覆盖已经初始化的 console.json。\n')
dump(dst/'audit/完整性检查.json',dict(runtimeHandoffMatches=185,settingScriptsMatch=True,gameServer=sha(rt/'bin/gameserver/gameserver64.exe'),shop=sha(rt/'bin/commonconfig/setting/shop.txt'),attribute=sha(rt/rel),schemaTables=24,schemaVersion=8,initialized=False,gameStarted=False))
manifest=dst/'package-manifest.private.json'
entries=[]
for p in sorted(dst.rglob('*')):
 assert not p.is_symlink() and not p.is_junction(),p
 if p.is_file() and p!=manifest:entries.append(dict(path=p.relative_to(dst).as_posix(),size=p.stat().st_size,sha256=sha(p)))
dump(manifest,dict(configuration='Release',services='mysql account guard certserver nameserver dbserver balanceserver manageserver loginserver gateserver gameserver'.split(),files=entries))
print('files',len(entries)+1,'bytes',sum(e['size'] for e in entries),flush=True)
sums=[]
for d,z in [(console,dst.parent/'ws-console-20261214-v1.zip'),(dst,dst.with_suffix('.zip'))]:
 with zipfile.ZipFile(z,'x',zipfile.ZIP_DEFLATED,compresslevel=1,allowZip64=True) as w:
  for p in sorted(d.rglob('*')):w.write(p,p.relative_to(d.parent).as_posix())
 print('packed',z.name,z.stat().st_size,flush=True)
 with zipfile.ZipFile(z) as w:
  assert w.testzip() is None
  if d==dst:
   assert sum(not x.is_dir() for x in w.infolist())==len(entries)+1
   for e in entries:
    with w.open(dst.name+'/'+e['path']) as h:assert hashlib.file_digest(h,'sha256').hexdigest().upper()==e['sha256'],e['path']
 sums.append(sha(z)+'  '+z.name)
 print('verified',sums[-1],flush=True)
save(dst.parent/(dst.name+'-SHA256.txt'),'\n'.join(sums)+'\n')

