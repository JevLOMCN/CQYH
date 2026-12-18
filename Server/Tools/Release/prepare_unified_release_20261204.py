from pathlib import Path
import hashlib, json, shutil, zipfile

ROOT = Path('D:/1.05')
RUNTIME = ROOT/'releases/ws-release-20261201-v2/runtime'
OUT = ROOT/'releases/Today-All-Fixes-20261204'
REPO = ROOT/'1.05CQYH/CQYH'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
expected = {
 'bin/gameserver/gameserver64.exe':'2d4f2a0a4c5ca0984b2d174993829c90544f3fe5d551c197c5e67525bc2bbc7c',
 'bin/gateserver/gateserver64.exe':'3cb4785c3fbe82b44b705cbad3ea7eef0dbcdc8de09d5cdafa5b37a86d0c368c',
 'bin/manageserver/manageserver64.exe':'8e447bf7638920fe413010f62be6ec71f761fb88d99bf0a755e866dfb3b87b3c',
}
paths = list(expected) + [
 'bin/commonconfig/setting/spell.txt',
 'bin/commonconfig/setting/spell_var.txt',
 'bin/commonconfig/setting/modifier_tree.mdf',
 'bin/commonconfig/setting/item_armor.txt',
 'bin/commonconfig/setting/mount.txt',
 'bin/commonconfig/setting/ws_auto_loot.txt',
 'bin/commonconfig/script/item/mount_wing.lua',
 'bin/commonconfig/script/item/package.lua',
 'bin/ws-teleport-link-map.txt',
]
sources = [(RUNTIME/p, Path('服务端/runtime')/p) for p in paths]
console = ROOT/'releases/Console-Ready-Fix-20261204/开区管理控制台/开区管理控制台.exe'
sources.append((console,Path('控制台/开区管理控制台.exe')))
client = ROOT/'releases/Rogue-Skills-Fix-20261204/客户端'
sources += [(p,Path('客户端')/p.relative_to(client)) for p in sorted(client.rglob('*.upk'))]
assert len(sources)==18
for p,h in expected.items():
 assert sha(RUNTIME/p)==h, f'Runtime changed: {p}'
# All today's independent data candidates must agree with the final runtime.
checks = {
 'Skill-Equip-Quest-Rank-20261204':['bin/commonconfig/setting/item_armor.txt'],
 'Mount-Resource-RuneBag-Fix-20261204':['bin/commonconfig/setting/mount.txt','bin/commonconfig/script/item/mount_wing.lua','bin/commonconfig/script/item/package.lua'],
 'Portal-Link-Fix-20261204':['bin/ws-teleport-link-map.txt'],
 'Rogue-Skills-Fix-20261204':['bin/commonconfig/setting/spell.txt','bin/commonconfig/setting/spell_var.txt','bin/commonconfig/setting/modifier_tree.mdf'],
}
for case,ps in checks.items():
 for p in ps:
  assert sha(ROOT/'releases'/case/'runtime'/p)==sha(RUNTIME/p), (case,p)
OUT.mkdir(exist_ok=True)
files=[]
for src,rel in sources:
 dst=OUT/rel; dst.parent.mkdir(parents=True,exist_ok=True)
 shutil.copy2(src,dst)
 assert sha(src)==sha(dst)
 files.append(dict(path=rel.as_posix(),sha256=sha(dst),bytes=dst.stat().st_size))
manual=OUT/'手动合并_仅缺少21007时'
manual.mkdir(exist_ok=True)
shutil.copy2(ROOT/'releases/Mount-Resource-RuneBag-Fix-20261204/21007-缺失时添加行.txt',manual/'21007-缺失时添加行.txt')
evidence = {
 'instant_buffs':'rogue-instant-buffs/live-1.json',
 'rogue_animation':'rogue-animation/live-1.json',
 'promotion_ranking':'promotions-ranking/live-1.json',
 'wargear':'wargear-followup/live-final.json',
 'auto_run':'auto-battle/live-motion-2.json',
 'auto_loot':'auto-battle/live-loot-final.json',
 'random_resume':'auto-battle/live-random-resume.json',
 'protection_routes':'auto-battle/live-protection-routes.json',
}
ev=[]
for name,p in evidence.items():
 src=ROOT/'compat-audit-20261204'/p
 assert src.is_file(),src
 ev.append(dict(name=name,path=str(src),sha256=sha(src)))
manifest=dict(date='2026-12-04',branch='codex/ws-sync-105',files=files,
 server_files=12,console_files=1,client_files=5,remote_deployed=False,
 gui_verified=False,requires_existing_v2=True,requires_database_migration=False,
 critical_stall_issue='Deferred by user; not fixed; no diagnostic build included',
 evidence=ev)
(OUT/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
report=REPO/'Documentation/WS_RELEASE_20261204.md'
assert report.is_file()
shutil.copy2(report,OUT/'部署说明.md')
payload=set(x['path'] for x in files)
actual=set(p.relative_to(OUT).as_posix() for folder in ['服务端','控制台','客户端'] for p in (OUT/folder).rglob('*') if p.is_file())
assert payload==actual, (actual-payload,payload-actual)
archive=OUT.with_suffix('.zip')
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for p in sorted(OUT.rglob('*')):
  if p.is_file():z.write(p,p.relative_to(OUT))
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None
 for f in files:
  assert hashlib.sha256(z.read(f['path'])).hexdigest()==f['sha256']
print(json.dumps(dict(directory=str(OUT),archive=str(archive),files=len(files),archive_bytes=archive.stat().st_size,sha256=sha(archive),verified=True),ensure_ascii=False))
