"""Stop runtime, backup/replace GS+Gate, keep silver lua, stage client title, restart."""
from pathlib import Path
import hashlib, json, shutil, subprocess, sys, time

BASE = Path(__file__).resolve().parent
RUNTIME = Path(r'D:/1.05/server-runtime-ws')
PY = sys.executable
GS = RUNTIME / 'bin/gameserver/gameserver64_d.exe'
GATE = RUNTIME / 'bin/gateserver/gateserver64_d.exe'
GS_SRC = BASE / 'binary-privilege-20261201/gameserver64_d.exe'
GATE_SRC = BASE / 'gate-binary-privilege-20261201/gateserver64_d.exe'
TITLE_SRC = BASE / 'title-only-mafa/title.encrypted.txt'
TITLE_DST = Path(r'D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/title.txt')
SILVER = RUNTIME / 'bin/commonconfig/script/item/silver_packs.lua'
MAIN = RUNTIME / 'bin/commonconfig/script/item/main.lua'


def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


assert GS_SRC.exists() and GATE_SRC.exists() and TITLE_SRC.exists() and SILVER.exists()
assert 'silver_packs.lua' in MAIN.read_text(encoding='utf-8', errors='ignore')

subprocess.run([PY, str(RUNTIME / 'ws_runtime.py'), 'stop', '--runtime', str(RUNTIME)], check=True)
backup = BASE / ('deployment-privilege-silver-title-' + time.strftime('%Y%m%d-%H%M%S'))
backup.mkdir()
records = []
for i, (target, source) in enumerate([(GS, GS_SRC), (GATE, GATE_SRC), (TITLE_DST, TITLE_SRC)]):
    saved = backup / f'{i}-{target.name}'
    shutil.copy2(target, saved)
    records.append({
        'target': str(target),
        'source': str(source.resolve()),
        'backup': str(saved.resolve()),
        'before_sha256': sha(saved),
        'candidate_sha256': sha(source),
    })
    shutil.copy2(source, target)
    assert sha(target) == sha(source)

# Keep silver scripts already written under runtime; snapshot hashes for rollback awareness.
records.append({
    'target': str(SILVER),
    'source': str(SILVER.resolve()),
    'backup': None,
    'before_sha256': None,
    'candidate_sha256': sha(SILVER),
    'note': 'silver_packs.lua already in runtime; restart reloads',
})

manifest = {
    'records': records,
    'status': 'applied-awaiting-ready',
    'ws_verified': False,
    'gui_verified': False,
    'gs_sha256': sha(GS),
    'gate_sha256': sha(GATE),
    'title_sha256': sha(TITLE_DST),
    'silver_sha256': sha(SILVER),
}
(backup / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
print(json.dumps({'backup': str(backup), 'gs': manifest['gs_sha256'], 'gate': manifest['gate_sha256']}, ensure_ascii=False))
subprocess.run([PY, str(RUNTIME / 'ws_runtime.py'), 'start', '--runtime', str(RUNTIME)], check=True)
