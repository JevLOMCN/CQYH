from pathlib import Path
import hashlib, json, shutil, subprocess, sys, time

BASE = Path(__file__).resolve().parent
RUNTIME = Path(r'D:/1.05/server-runtime-ws')
PY = sys.executable
GS = RUNTIME / 'bin/gameserver/gameserver64_d.exe'
SRC = BASE / 'binary-privilege-fix-20261201/gameserver64_d.exe'


def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


assert SRC.exists()
subprocess.run([PY, str(RUNTIME / 'ws_runtime.py'), 'stop', '--runtime', str(RUNTIME)], check=True)
backup = BASE / ('deployment-privilege-fix-' + time.strftime('%Y%m%d-%H%M%S'))
backup.mkdir()
saved = backup / '0-gameserver64_d.exe'
shutil.copy2(GS, saved)
shutil.copy2(SRC, GS)
assert sha(GS) == sha(SRC)
manifest = {
    'records': [{
        'target': str(GS),
        'source': str(SRC.resolve()),
        'backup': str(saved.resolve()),
        'before_sha256': sha(saved),
        'candidate_sha256': sha(SRC),
    }],
    'status': 'applied-awaiting-ready',
    'gs_sha256': sha(GS),
    'gate_unchanged': True,
    'note': 'defer privilege sync/title gift until in-world Tick; fix enter stall',
}
(backup / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
print(json.dumps({'backup': str(backup), 'gs': manifest['gs_sha256']}, ensure_ascii=False))
subprocess.run([PY, str(RUNTIME / 'ws_runtime.py'), 'start', '--runtime', str(RUNTIME)], check=True)
