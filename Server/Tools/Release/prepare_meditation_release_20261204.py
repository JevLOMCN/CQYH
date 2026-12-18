"""Extend the immutable first daily package with the two verified server files."""
from pathlib import Path
import hashlib, json, shutil, zipfile

ROOT=Path('D:/1.05')
REPO=Path(__file__).resolve().parents[3]
BASE=ROOT/'releases/Today-All-Fixes-20261204'
OUT=ROOT/'releases/Today-All-Fixes-20261204-v2'
RT=ROOT/'releases/ws-release-20261201-v2/runtime'
CASE=ROOT/'compat-audit-20261204/meditation-gift'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert json.loads((CASE/'live-final.json').read_text(encoding='utf-8'))['success']
first=json.loads((CASE/'live-1.json').read_text(encoding='utf-8'))
assert len(first['classes'])==7 and all(x['quantity']==100 and x['meditation']==2 for x in first['classes'])
assert sha(RT/'bin/gameserver/gameserver64.exe')=='9ee548424fd34232c1dd2e93ee0816681e675e41f2336d27e8077cc081e4214d'
assert sha(RT/'bin/commonconfig/setting/aura.txt')=='46d41329a472ad4f04eabfa21ac4b59926164e4be7d25501c35c73f699b162d1'
m=json.loads((BASE/'manifest.json').read_text(encoding='utf-8'))
for f in m['files']:assert sha(BASE/f['path'])==f['sha256']
shutil.copytree(BASE,OUT,dirs_exist_ok=True)
for rel in ['bin/gameserver/gameserver64.exe','bin/commonconfig/setting/aura.txt']:
 dst=OUT/'服务端/runtime'/rel;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(RT/rel,dst)
m['files']=[dict(path=f['path'],sha256=sha(OUT/f['path']),bytes=(OUT/f['path']).stat().st_size) for f in m['files']]
rel='服务端/runtime/bin/commonconfig/setting/aura.txt'
m['files'].append(dict(path=rel,sha256=sha(OUT/rel),bytes=(OUT/rel).stat().st_size))
assert len(m['files'])==19
m.update(revision=2,server_files=13,remote_deployed=False,
         added_scope='Supreme rune gift 1500894 and meditation pill 91184; only GS+aura changed',
         meditation_evidence=dict(path=str(CASE/'live-final.json'),sha256=sha(CASE/'live-final.json')))
(OUT/'manifest.json').write_text(json.dumps(m,ensure_ascii=False,indent=2),encoding='utf-8')
shutil.copy2(REPO/'Documentation/WS_RELEASE_20261204_V2.md',OUT/'部署说明.md')
shutil.copy2(REPO/'Server/Tools/ClientServicesRepair/SUPREME_RUNE_MEDITATION_20261204.md',OUT/'礼包与冥想丹修复记录.md')
with zipfile.ZipFile(OUT.with_suffix('.zip'),'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for p in sorted(OUT.rglob('*')):
  if p.is_file():z.write(p,p.relative_to(OUT))
with zipfile.ZipFile(OUT.with_suffix('.zip')) as z:
 assert z.testzip() is None
 for f in m['files']:assert hashlib.sha256(z.read(f['path'])).hexdigest()==f['sha256']
print(json.dumps(dict(directory=str(OUT),archive=str(OUT.with_suffix('.zip')),files=19,bytes=OUT.with_suffix('.zip').stat().st_size,verified=True),ensure_ascii=False))
