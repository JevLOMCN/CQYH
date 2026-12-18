"""Compile only privilege-touched sources with production CL flags, then force-lib."""
from pathlib import Path
import re, subprocess, sys

base = Path(__file__).resolve().parent
tlog = Path(
    r'D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameworld/gameworld.dir/Debug/gameworld.tlog/CL.command.1.tlog'
)
text = tlog.read_text(encoding='utf-16')
wanted = [
    'WS_PRIVILEGE_RUNTIME.CPP',
    '\\OBJECT\\ROLE.CPP',
    '/OBJECT/ROLE.CPP',
]
cmds = []
for part in text.split('^'):
    up = part.upper().replace('/', '\\')
    if any(name.replace('/', '\\') in up for name in wanted):
        cmds.append(part.strip())
assert len(cmds) >= 2, ('missing CL commands', [c[:80] for c in cmds])
vcvars = Path(r'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
cwd = Path(r'D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameworld')
for i, cmd in enumerate(cmds):
    cmd = re.sub(r'/Yu"[^"]+"', '', cmd)
    cmd = re.sub(r'/Fp"[^"]+"', '', cmd)
    if '/Y-' not in cmd:
        cmd = cmd.replace('/c ', '/c /Y- /FS ', 1)
    rsp = base / f'privilege_only_{i}.rsp'
    rsp.write_text(cmd, encoding='utf-8')
    bat = base / f'privilege_only_{i}.cmd'
    bat.write_text(
        '@echo off\n'
        f'call "{vcvars}" -vcvars_ver=14.43 >nul\n'
        f'cd /d "{cwd}"\n'
        f'cl.exe @"{rsp}"\n'
        'exit /b %errorlevel%\n',
        encoding='ascii',
    )
    result = subprocess.run(['cmd', '/c', str(bat)], capture_output=True)
    (base / f'privilege_only_{i}.log').write_bytes(result.stdout + result.stderr)
    print({'file': i, 'cl_exit': result.returncode})
    print((result.stdout + result.stderr).decode('gbk', errors='replace')[-600:])
    if result.returncode:
        raise SystemExit(result.returncode)
raise SystemExit(subprocess.call([sys.executable, str(base / 'force_lib_gameworld.py')]))

