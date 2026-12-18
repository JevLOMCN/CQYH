"""Stage hash-checked incremental releases; never copy instance secrets or player data."""
from __future__ import annotations
import argparse
import datetime as dt
import hashlib
import json
import re
from pathlib import Path, PurePosixPath, PureWindowsPath
import shutil
import os
import zipfile

PROTECTED_FILES = {
    'runtime/my.ini', 'runtime/mysql-admin.cnf', 'runtime/credentials.json',
    'runtime/runtime-layout.json', 'runtime/launcher.json', 'runtime/.cqyh-python',
    'runtime/processes.json', 'runtime/ws-account-process.json', 'runtime/database-imported.flag',
    'runtime/bin/ws-compat.ini', 'runtime/bin/nameserver.ini',
    'runtime/bin/new-role-test-mode.flag',
    'runtime/bin/nameserver/nameserver.ini', 'runtime/bin/loginserver/auth-ticket.ini',
    '开区管理控制台/console.json', '开区管理控制台/zones.json',
}
PROTECTED_PREFIXES = ('data/', 'runtime/private/', 'runtime/logs/', 'runtime/reports/',
    'runtime/backups/', 'runtime/bin/log/', 'runtime/bin/cache/',
    'runtime/bin/globalconfig/', 'runtime/bin/_guard/guardconfig/')

def safe_relative(value: str) -> str:
    value = value.replace('\\', '/')
    p = PurePosixPath(value)
    if not value or p.is_absolute() or PureWindowsPath(value).drive or any(x in {'..', '.'} for x in value.split('/')) or any(ch in value for ch in '<>:"|?*'):
        raise ValueError('Unsafe relative path: ' + value)
    return p.as_posix()

def protected(value: str) -> bool:
    value = safe_relative(value).lower()
    return value in PROTECTED_FILES or value.startswith(PROTECTED_PREFIXES) or value.endswith(('.lock', '.pid', '.pyc'))

def digest(path: Path) -> str:
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

def write_json(path: Path, value) -> None:
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')

def stage(args) -> None:
    source = Path(args.source).resolve()
    baseline = Path(args.baseline).resolve()
    output = Path(args.output).resolve()
    if output.exists():
        raise ValueError('Output exists; choose a new versioned patch directory: ' + str(output))
    if source == output or source in output.parents or baseline == output or baseline in output.parents:
        raise ValueError('Patch output must be outside source/baseline trees.')
    mapping = json.loads(Path(args.mapping).read_text(encoding='utf-8-sig'))['files']
    entries = []
    seen = set()
    for row in mapping:
        src_rel = safe_relative(row['source'])
        target_rel = safe_relative(row['target'])
        if target_rel.lower() in seen:
            raise ValueError('Duplicate target: ' + target_rel)
        seen.add(target_rel.lower())
        if protected(target_rel):
            raise ValueError('Instance configuration/data cannot be an incremental payload: ' + target_rel)
        src = (source / src_rel).resolve()
        if not src.is_relative_to(source) or not src.is_file():
            raise ValueError('Missing or out-of-root source: ' + str(src))
        old = baseline / target_rel
        if old.exists() and not old.is_file():
            raise ValueError('Target is not a file: ' + str(old))
        new_hash = digest(src)
        old_hash = digest(old) if old.exists() else None
        if new_hash == old_hash:
            continue
        entry = {'path': target_rel, 'sha256': new_hash, 'before_sha256': old_hash, 'bytes': src.stat().st_size, 'source': src_rel}
        known = row.get('accepted_before_sha256', [])
        if not isinstance(known, list) or any(not isinstance(v, str) or not re.fullmatch('[0-9a-fA-F]{64}', v) for v in known):
            raise ValueError('Known prior versions must be explicit SHA256 values: ' + target_rel)
        if known:
            entry['accepted_before_sha256'] = sorted({v.lower() for v in known})
        entries.append(entry)
    if not entries:
        raise ValueError('No changed files; no empty patch created.')
    output.mkdir(parents=True)
    for entry in entries:
        dst = output / 'payload' / entry['path']
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source / entry.pop('source'), dst)
    manifest = {'format': 1, 'patch_id': args.id, 'created_utc': dt.datetime.now(dt.timezone.utc).isoformat(),
        'scope': args.scope, 'files': entries, 'preserve_instance_configuration': True,
        'database_migrations': 'none; this updater never executes SQL or initializes a database',
        'runtime_acceptance': 'not performed by packaging/updater'}
    write_json(output / 'patch-manifest.json', manifest)
    shutil.copy2(Path(__file__).with_name('Apply-IncrementalPatch.ps1'), output / 'Apply-Patch.ps1')
    (output / '使用说明.txt').write_text(
        '增量补丁：' + args.id + '\n'
        '先备份并正常停止受影响的程序，再用PowerShell运行：\n'
        'powershell -NoProfile -ExecutionPolicy Bypass -File .\\Apply-Patch.ps1 -TargetRoot C:\\CQYH -CheckOnly\n'
        '确认预检通过，再去掉-CheckOnly运行。TargetRoot必须是含runtime和开区管理控制台的发布根目录。\n'
        '控制台补丁只需关闭旧控制台；涉及runtime的补丁须先正常停止本区全部进程，并以管理员运行。\n'
        '不修改数据库、私有配置或本区地址；不自动停启服务。哈希不符会中止，禁止用强制覆盖规避。\n'
        '目标文件已经是补丁版本会跳过；备份和结果保存在目标目录patch-backups中。\n', encoding='utf-8')
    if args.zip:
        archive = Path(str(output) + '.zip')
        with zipfile.ZipFile(archive, 'x', compression=zipfile.ZIP_DEFLATED, compresslevel=1) as z:
            for file in output.rglob('*'):
                if file.is_file():
                    z.write(file, file.relative_to(output))
    print(json.dumps({'patch': str(output), 'changed_files': len(entries), 'payload_bytes': sum(e['bytes'] for e in entries)}, ensure_ascii=False))

def snapshot(args) -> None:
    root = Path(args.root).resolve()
    files = [{'path': p.relative_to(root).as_posix(), 'bytes': p.stat().st_size, 'sha256': digest(p)}
             for p in sorted(root.rglob('*')) if p.is_file() and p.name != 'FILE_MANIFEST.json'
             and not any(part in {'patch-backups', 'PATCH_HISTORY'} for part in p.relative_to(root).parts)]
    write_json(root / 'FILE_MANIFEST.json', {'format': 2, 'label': args.label,
        'created_utc': dt.datetime.now(dt.timezone.utc).isoformat(),
        'purpose': 'distribution snapshot; instance configuration changes after setup are expected',
        'runtime_started_by_snapshot': False, 'files': files,
        'total_bytes': sum(p['bytes'] for p in files)})
    print(json.dumps({'root': str(root), 'files': len(files), 'bytes': sum(p['bytes'] for p in files)}, ensure_ascii=False))

def promote_distribution(args) -> None:
    """Build-machine asset promotion only; initialized instances must use the admin PS updater."""
    root=Path(args.root).resolve();patch=Path(args.package).resolve();backup=Path(args.backup).resolve()
    metadata=json.loads((root/'FILE_MANIFEST.json').read_text(encoding='utf-8'))
    if not metadata.get('purpose','').startswith('distribution snapshot'):
        raise ValueError('Not an explicit distribution snapshot')
    if (root/'runtime/database-imported.flag').exists() or any(p.is_file() for p in (root/'data').rglob('*')):
        raise ValueError('Initialized/player-data instances cannot use build-machine promotion')
    if backup==root or backup.is_relative_to(root) or backup.exists():
        raise ValueError('Use a new external backup directory')
    manifest=json.loads((patch/'patch-manifest.json').read_text(encoding='utf-8'));plans=[]
    for row in manifest['files']:
        rel=safe_relative(row['path'])
        if protected(rel):raise ValueError('Protected instance path: '+rel)
        target=(root/rel).resolve();source=(patch/'payload'/rel).resolve()
        if not target.is_relative_to(root) or not source.is_relative_to(patch/'payload'):
            raise ValueError('Resolved path escaped its declared root')
        if digest(source)!=row['sha256']:raise ValueError('Payload checksum mismatch: '+rel)
        before=digest(target) if target.exists() else None
        if before==row['sha256']:continue
        if before not in [row['before_sha256'],*row.get('accepted_before_sha256',[])]:
            raise ValueError('Distribution baseline changed: '+rel)
        plans.append((rel,source,target,before))
    backup.mkdir(parents=True)
    for rel,source,target,before in plans:
        if before is not None:
            saved=backup/rel;saved.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(target,saved)
    changed=[]
    try:
        for rel,source,target,before in plans:
            if (digest(target) if target.exists() else None)!=before:raise ValueError('Concurrent change: '+rel)
            target.parent.mkdir(parents=True,exist_ok=True);temp=target.with_name(target.name+'.distribution-new')
            shutil.copy2(source,temp);os.replace(temp,target);changed.append((rel,target,before))
            if digest(target)!=digest(source):raise ValueError('Copied checksum mismatch: '+rel)
    except Exception:
        for rel,target,before in reversed(changed):
            if before is None:target.unlink()
            else:shutil.copy2(backup/rel,target)
        raise
    write_json(backup/'applied-manifest.json',manifest)
    print(json.dumps({'distribution':str(root),'updated_files':len(plans),'backup':str(backup),'services_started':False},ensure_ascii=False))

def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    cmd = commands.add_parser('stage')
    for key in ('source', 'baseline', 'mapping', 'output', 'id'):
        cmd.add_argument('--' + key, required=True)
    cmd.add_argument('--scope', default='managed program/configuration files only')
    cmd.add_argument('--zip', action='store_true')
    cmd.set_defaults(func=stage)
    cmd = commands.add_parser('snapshot')
    cmd.add_argument('--root', required=True)
    cmd.add_argument('--label', required=True)
    cmd.set_defaults(func=snapshot)
    cmd=commands.add_parser('promote-distribution')
    for key in ('root','package','backup'):cmd.add_argument('--'+key,required=True)
    cmd.set_defaults(func=promote_distribution)
    args = parser.parse_args()
    args.func(args)

if __name__ == '__main__':
    main()
