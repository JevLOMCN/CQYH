from pathlib import Path
import hashlib, json, shutil, time, subprocess, sys

BASE = Path(__file__).resolve().parent
EXE = Path(r'D:/1.05/server-runtime-ws/bin/gameserver/gameserver64_d.exe')
BINARY = BASE / 'binary-remaining-area-fix-20261201/gameserver64_d.exe'
RUNTIME_PY = Path(r'D:/1.05/server-runtime-ws/ws_runtime.py')
PY = sys.executable

def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()

subprocess.run([PY, str(RUNTIME_PY), 'stop', '--runtime', r'D:/1.05/server-runtime-ws'], check=True)
backup = BASE / ('deployment-remaining-areafix-' + time.strftime('%Y%m%d-%H%M%S'))
backup.mkdir()
saved = backup / '0-gameserver64_d.exe'
shutil.copy2(EXE, saved)
assert sha(EXE) == sha(saved)
assert BINARY.exists()
shutil.copy2(BINARY, EXE)
assert sha(EXE) == sha(BINARY)
manifest = {
    'records': [{
        'target': str(EXE),
        'source': str(BINARY.resolve()),
        'backup': str(saved.resolve()),
        'before_sha256': sha(saved),
        'candidate_sha256': sha(BINARY),
        'new_file': False,
    }],
    'status': 'applied-awaiting-ready',
    'ws_verified': False,
    'gui_verified': False,
    'gate_unchanged': True,
    'config_unchanged': True,
}
(backup / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
print(json.dumps({'backup': str(backup), 'gs': sha(EXE)}, ensure_ascii=False))
subprocess.run([PY, str(RUNTIME_PY), 'start', '--runtime', r'D:/1.05/server-runtime-ws'], check=True)
