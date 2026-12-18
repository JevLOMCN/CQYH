from pathlib import Path
import hashlib, json, re, subprocess

base = Path(r'D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\gate-binary-privilege-20261201')
build = Path(r'D:\1.05\1.05CQYH\CQYH\Server\build\vs2022\NewServer\src\gateserver')
objs = sorted((build / 'gateserver.dir/Debug').glob('*.obj'))
assert any(o.name.lower() == 'ws_privilege_protocol.obj' for o in objs)
assert any(o.name.lower() == 'ws_talent_protocol.obj' for o in objs)
tlog = build / 'gateserver.dir/Debug/gateserver.tlog/link.command.1.tlog'
lines = tlog.read_text(encoding='utf-16').splitlines()
assert lines[0].startswith('^')
args = '\n'.join(lines[1:])
parts = re.split(r'\s+', args.strip())
kept = [p for p in parts if not p.lower().endswith('.obj')]
text = ' '.join(kept)
for option, ext in [('OUT', 'exe'), ('PDB', 'pdb'), ('ILK', 'ilk'), ('IMPLIB', 'lib')]:
    repl = '/' + option + ':"' + str(base / ('gateserver64_d.' + ext)) + '"'
    text, n = re.subn('/' + option + r':"[^"]+"', lambda m, r=repl: r, text, flags=re.I)
    if n == 0:
        text += ' ' + repl
text += ' ' + ' '.join('"' + str(o) + '"' for o in objs)
rsp = base / 'gate_full.rsp'
rsp.write_text(text, encoding='utf-16')
cmd = base / 'link_full.cmd'
cmd.write_text(
    '@echo off\n'
    'call "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\n'
    'link.exe @"' + str(rsp) + '"\n'
    'exit /b %errorlevel%\n',
    encoding='ascii',
)
result = subprocess.run(['cmd', '/c', str(cmd)], cwd=build, capture_output=True)
(base / 'link_full.log').write_bytes(result.stdout + result.stderr)
exe = base / 'gateserver64_d.exe'
manifest = {'success': result.returncode == 0, 'exit': result.returncode, 'objs': len(objs)}
if exe.exists():
    manifest['sha256'] = hashlib.sha256(exe.read_bytes()).hexdigest()
    manifest['size'] = exe.stat().st_size
(base / 'manifest_full.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
print(json.dumps(manifest))
print((result.stdout + result.stderr).decode('gbk', 'replace')[-1200:])
raise SystemExit(result.returncode)
