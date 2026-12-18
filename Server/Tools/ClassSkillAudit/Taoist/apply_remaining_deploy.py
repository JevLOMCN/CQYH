"""Apply or rollback prepared remaining-Taoist deployment records."""
from pathlib import Path
import argparse, hashlib, json, shutil

SKIP = {'validation.json'}

def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    p = argparse.ArgumentParser()
    p.add_argument('action', choices=['apply', 'rollback'])
    p.add_argument('--manifest', type=Path, required=True)
    a = p.parse_args()
    m = json.loads(a.manifest.read_text(encoding='utf-8'))
    records = [r for r in m['records'] if Path(r['source']).name not in SKIP]
    for r in records:
        target = Path(r['target'])
        if a.action == 'apply':
            source = Path(r['source'])
            assert sha(source) == r['candidate_sha256']
            if r['backup'] is None:
                assert not target.exists()
            else:
                assert sha(target) == r['before_sha256'], f'Target drifted: {target}'
        else:
            if r['backup'] is None:
                assert target.exists() and sha(target) == r['candidate_sha256']
                continue
            source = Path(r['backup'])
            assert sha(source) == r['before_sha256']
    for r in records:
        target = Path(r['target'])
        if a.action == 'rollback' and r['backup'] is None:
            target.unlink()
            continue
        source = Path(r['source'] if a.action == 'apply' else r['backup'])
        shutil.copy2(source, target)
        assert sha(target) == sha(source)
    if a.action == 'apply':
        for name, digest in m.get('protect_hashes', {}).items():
            path = Path(r'D:/1.05/server-runtime-ws/bin/commonconfig/setting') / name
            assert sha(path) == digest, f'Protected config changed: {name}'
    m['status'] = 'applied-awaiting-ready' if a.action == 'apply' else 'restored-awaiting-ready'
    m['applied_records'] = [Path(r['source']).name for r in records]
    a.manifest.write_text(json.dumps(m, ensure_ascii=False, indent=2), encoding='utf-8')
    print(json.dumps({'status': m['status'], 'files': m['applied_records']}, ensure_ascii=False))

if __name__ == '__main__':
    main()
