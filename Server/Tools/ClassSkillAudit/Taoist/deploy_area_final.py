from pathlib import Path
import hashlib, json, shutil, time, subprocess, sys

BASE = Path(__file__).resolve().parent
EXE = Path(r'D:/1.05/server-runtime-ws/bin/gameserver/gameserver64_d.exe')
OUT = BASE / 'binary-remaining-area-final-20261201'
PY = sys.executable

def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()

subprocess.run([PY, str(BASE / 'stage_binary.py'), '--output', str(OUT)], check=True)
binary = OUT / 'gameserver64_d.exe'
subprocess.run([PY, r'D:/1.05/server-runtime-ws/ws_runtime.py', 'stop', '--runtime', r'D:/1.05/server-runtime-ws'], check=True)
backup = BASE / ('deployment-remaining-areafinal-' + time.strftime('%Y%m%d-%H%M%S'))
backup.mkdir()
saved = backup / '0-gameserver64_d.exe'
shutil.copy2(EXE, saved)
shutil.copy2(binary, EXE)
assert sha(EXE) == sha(binary)
(backup / 'manifest.json').write_text(json.dumps({
    'records': [{'target': str(EXE), 'source': str(binary.resolve()), 'backup': str(saved.resolve()),
                 'before_sha256': sha(saved), 'candidate_sha256': sha(binary), 'new_file': False}],
    'status': 'applied-awaiting-ready', 'ws_verified': False, 'gui_verified': False,
    'gate_unchanged': True, 'config_unchanged': True, 'note': 'area TargetObjectType/region snapshot fix',
}, ensure_ascii=False, indent=2), encoding='utf-8')
print(json.dumps({'backup': str(backup), 'gs': sha(EXE)}, ensure_ascii=False))
subprocess.run([PY, r'D:/1.05/server-runtime-ws/ws_runtime.py', 'start', '--runtime', r'D:/1.05/server-runtime-ws'], check=True)
