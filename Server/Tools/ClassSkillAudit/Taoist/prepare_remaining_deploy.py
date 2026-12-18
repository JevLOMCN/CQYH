"""Prepare SHA-checked deploy records for remaining Taoist candidate."""
from pathlib import Path
import hashlib, json, shutil, time

BASE = Path(__file__).resolve().parent
RUNTIME = Path(r'D:/1.05/server-runtime-ws')
SETTING = RUNTIME / 'bin/commonconfig/setting'
EXE = RUNTIME / 'bin/gameserver/gameserver64_d.exe'
CANDIDATE = BASE / 'serial-remaining-20261201-v1'
BINARY = BASE / 'binary-remaining-20261201/gameserver64_d.exe'

def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    report = json.loads((CANDIDATE / 'manifest.json').read_text(encoding='utf-8'))
    for name, digest in report['input_sha256'].items():
        current = sha(SETTING / name) if (SETTING / name).exists() else None
        assert current == digest, f'Baseline drift: {name}'
    setting = CANDIDATE / 'setting'
    changed = []
    for path in sorted(setting.iterdir()):
        if path.name in ('manifest.json',):
            continue
        before = sha(SETTING / path.name) if (SETTING / path.name).exists() else None
        after = sha(path)
        if before != after:
            changed.append(path.name)
    assert 'taoist_domain_runes.txt' in changed
    for required in ('spell.txt', 'spell_var.txt', 'spell_progress.txt', 'rune.txt', 'modifier_tree.mdf'):
        assert required in changed, required
    backup = BASE / ('deployment-remaining-' + time.strftime('%Y%m%d-%H%M%S'))
    backup.mkdir()
    records = []
    files = [(SETTING / n, setting / n) for n in changed] + [(EXE, BINARY)]
    for i, (target, source) in enumerate(files):
        saved = backup / (f'{i}-{target.name}') if target.exists() else None
        if saved:
            shutil.copy2(target, saved)
            assert sha(target) == sha(saved)
        records.append({
            'target': str(target),
            'source': str(source.resolve()),
            'backup': str(saved.resolve()) if saved else None,
            'before_sha256': sha(saved) if saved else None,
            'candidate_sha256': sha(source),
            'new_file': saved is None,
        })
    protect = {}
    for name in ('aura.txt', 'npc.txt', 'new_ai.txt', 'pet.txt', 'taoist_moon.txt', 'taoist_domain.txt'):
        protect[name] = sha(SETTING / name)
    out = {
        'records': records,
        'protect_hashes': protect,
        'candidate': str(CANDIDATE.resolve()),
        'binary_sha256': sha(BINARY),
        'mdf_after': report['mdf_after'],
        'status': 'prepared',
        'ws_verified': False,
        'gui_verified': False,
        'gate_unchanged': True,
    }
    path = backup / 'manifest.json'
    path.write_text(json.dumps(out, ensure_ascii=False, indent=2), encoding='utf-8')
    print(json.dumps({'manifest': str(path), 'changed': changed, 'binary': out['binary_sha256']}, ensure_ascii=False))

if __name__ == '__main__':
    main()
