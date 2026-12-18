"""Assemble an isolated WS Release candidate; never starts/stops live services.

Contains private configuration copied from the authorized runtime. Output must
remain outside Git and outside public HTTP/download directories.
"""
import argparse
import hashlib
import json
import shutil
import sys
from pathlib import Path

SERVICES = ('gameserver', 'gateserver', 'manageserver', 'dbserver',
            'balanceserver', 'loginserver', 'nameserver')


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def copy_tree(source, target):
    # symlinks=False deliberately materializes directory junction targets.
    def ignored(directory, names):
        return [n for n in names if n.lower() in {'log', 'logs', 'cache', '__pycache__'}
                or Path(n).suffix.lower() in {'.pdb', '.ilk', '.obj', '.pch', '.log', '.dmp'}]
    shutil.copytree(source, target, symlinks=False, ignore=ignored)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--runtime', type=Path, required=True)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--output', type=Path, required=True)
    ap.add_argument('--account-publish', type=Path, required=True)
    ap.add_argument('--python', type=Path, default=Path(sys.executable))
    ap.add_argument('--allow-private-config-copy', action='store_true')
    args = ap.parse_args()
    assert args.allow_private_config_copy, 'Explicit private configuration copy flag required'
    source, build, out = (p.resolve() for p in (args.runtime, args.build, args.output))
    assert not out.exists(), 'Use a new output directory; never overwrite a candidate'
    assert not out.is_relative_to(source) and not source.is_relative_to(out)
    binaries = {s: build / 'NewServer/src' / s / 'Release' / (s + '64.exe') for s in SERVICES}
    for path in binaries.values():
        assert path.is_file(), f'Missing Release binary: {path}'
    account = json.loads((source / 'runtime-layout.json').read_text(encoding='utf-8-sig'))
    out.mkdir(parents=True)
    copy_tree(source / 'bin', out / 'bin')
    copy_tree(args.account_publish.resolve(), out / 'account')
    copy_tree(source / 'vendor', out / 'vendor')
    for name in ('ws_runtime.py', 'control.py', 'console_signal.py', 'console_mode.py',
                 'item_binding_index.py', 'teleport_link_index.py', 'ws_quest_teleport_index.py',
                 'launcher.json', 'my.ini', 'mysql-admin.cnf', 'credentials.json',
                 'database-imported.flag'):
        shutil.copy2(source / name, out / name)
    for service, path in binaries.items():
        target = out / 'bin' / service
        for old in target.glob('*64_d.exe'):
            old.unlink()  # Only removes obsolete core binaries in new candidate.
        shutil.copy2(path, target / path.name)
        for dll in path.parent.glob('*.dll'):
            shutil.copy2(dll, target / dll.name)
    control = (out / 'control.py').read_text(encoding='utf-8-sig')
    assert "name+'64_d.exe'" in control and 'nameserver64_d.exe' in control
    control = control.replace("name+'64_d.exe'", "name+'64.exe'")
    control = control.replace('nameserver64_d.exe', 'nameserver64.exe')
    (out / 'control.py').write_text(control, encoding='utf-8')
    # Preserve existing Guard behavior; update only explicit core image names.
    for lua in (out / 'bin/_GUARD').rglob('*.lua'):
        raw = lua.read_bytes()
        for service in SERVICES:
            raw = raw.replace((service + '64_d.exe').encode(), (service + '64.exe').encode())
        lua.write_bytes(raw)
    private = out / 'private'
    private.mkdir()
    (out / 'logs').mkdir()
    shutil.copy2(Path(account['account_config']), private / 'appsettings.json')
    account['account_exe'] = str(out / 'account/WsAccountServer.exe')
    account['account_config'] = str(private / 'appsettings.json')
    (out / 'runtime-layout.json').write_text(json.dumps(account, indent=2), encoding='utf-8')
    # Keep actual datadir unchanged for a serialized local acceptance window.
    # Target-server migration must restore its database and update my.ini.
    ini = (out / 'my.ini').read_text(encoding='utf-8-sig')
    local_options = {'basedir': (out / 'vendor/mysql-26.10.0-winx64').as_posix(),
                     'log-error': (out / 'logs/mysql-error.log').as_posix(),
                     'pid-file': (out / 'mysql.pid').as_posix()}
    ini = '\n'.join(line.split('=', 1)[0] + '=' + local_options[line.split('=', 1)[0]]
                    if line.split('=', 1)[0] in local_options else line
                    for line in ini.splitlines()) + '\n'
    (out / 'my.ini').write_text(ini, encoding='utf-8')
    layout = json.loads((source / 'runtime-layout.json').read_text(encoding='utf-8-sig'))
    # Preserve provenance validation without requiring the whole developer client.
    client = Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame')
    reference = out / 'reference'
    reference.mkdir()
    for relative, name in (('Config/quest.txt', 'quest.txt'),
                           ('CookedPC/MapsGlobalInfo/GlobalMapsInfos.upk', 'GlobalMapsInfos.upk')):
        shutil.copy2(client / relative, reference / name)
    for filename, original, replacement in (
        ('ws_runtime.py', str(client / 'Config/quest.txt'), str(reference / 'quest.txt')),
        ('teleport_link_index.py', str(client / 'CookedPC/MapsGlobalInfo/GlobalMapsInfos.upk'),
         str(reference / 'GlobalMapsInfos.upk'))):
        path = out / filename
        text = path.read_text(encoding='utf-8-sig')
        expression = "Path(r'" + original + "')"
        assert expression in text, f'Unexpected validation source: {filename}'
        relative_expression = "(Path(__file__).resolve().parent / 'reference/" + Path(replacement).name + "')"
        path.write_text(text.replace(expression, relative_expression), encoding='utf-8')
    for action, label in (('start', '启动WS服务端'), ('stop', '关闭WS服务端'), ('status', '查看WS服务端状态')):
        (out / (label + '.cmd')).write_text('@echo off\n"' + str(args.python.resolve()) +
            '" "%~dp0ws_runtime.py" ' + action + ' --runtime "%~dp0."\npause\n', encoding='utf-8')
    # Never hard-code Codex cache Python into server.ps1 — resolve at runtime.
    py = str(args.python.resolve())
    preferred = '' if 'codex-runtimes' in py.replace('\\', '/').lower() else py.replace("'", "''")
    (out / 'server.ps1').write_text(
        "param([string]$Action='Status')\n"
        "$ErrorActionPreference = 'Stop'\n"
        "function Resolve-CqyhPython {\n"
        "  if ($env:CQYH_PYTHON -and (Test-Path -LiteralPath $env:CQYH_PYTHON)) { return $env:CQYH_PYTHON }\n"
        "  $marker = Join-Path $PSScriptRoot '.cqyh-python'\n"
        "  if (Test-Path -LiteralPath $marker) {\n"
        "    $p = (Get-Content -LiteralPath $marker -Raw).Trim()\n"
        "    if ($p -and ($p -notmatch 'codex-runtimes') -and (Test-Path -LiteralPath $p)) { return $p }\n"
        "  }\n"
        f"  $preferred = '{preferred}'\n"
        "  if ($preferred -and (Test-Path -LiteralPath $preferred)) { return $preferred }\n"
        "  $cmd = Get-Command python.exe -ErrorAction SilentlyContinue\n"
        "  if ($cmd -and $cmd.Source -and ($cmd.Source -notmatch 'WindowsApps') -and (Test-Path -LiteralPath $cmd.Source)) { return $cmd.Source }\n"
        "  foreach ($root in @(\"$env:LOCALAPPDATA\\Programs\\Python\",'C:\\Python312','C:\\Python311',\"$env:ProgramFiles\\Python312\")) {\n"
        "    if (-not (Test-Path -LiteralPath $root)) { continue }\n"
        "    $hit = Get-ChildItem -LiteralPath $root -Filter python.exe -Recurse -ErrorAction SilentlyContinue | Where-Object { $_.FullName -notmatch 'WindowsApps' } | Select-Object -First 1 -ExpandProperty FullName\n"
        "    if ($hit) { return $hit }\n"
        "  }\n"
        "  throw '找不到可用的 python.exe。请在开区管理控制台配置 Python，或安装 Python 3.11+ 并加入 PATH。'\n"
        "}\n"
        "$Python = Resolve-CqyhPython\n"
        "& $Python (Join-Path $PSScriptRoot 'control.py') ($Action.ToLowerInvariant())\n"
        "if($LASTEXITCODE -ne 0){throw 'Control command failed'}\n"
        "if($Action -eq 'Start'){\n $end=(Get-Date).AddMinutes(15)\n do {\n"
        "  $s=(& $Python (Join-Path $PSScriptRoot 'control.py') status) | ConvertFrom-Json\n"
        "  if($s.ready){exit 0}\n Start-Sleep -Seconds 2\n } while((Get-Date) -lt $end)\n throw 'READY timeout'\n}\n",
        encoding='utf-8')
    marker = out / '.cqyh-python'
    if preferred:
        marker.write_text(py + '\n', encoding='utf-8')
    elif marker.exists():
        marker.unlink()
    files = {p.relative_to(out).as_posix(): digest(p) for p in out.rglob('*') if p.is_file()}
    report = {'configuration': 'Release', 'services': list(SERVICES),
              'helper_binaries': 'existing certserver and Guard, not rebuilt',
              'private_config_included': True, 'database_included': False,
              'database_mode': 'existing datadir; stop original stack before acceptance',
              'source_ws_endpoint': layout['ws_endpoint'], 'sha256': files}
    (out.parent / 'package-manifest.private.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(json.dumps({'runtime': str(out), 'files': len(files), 'private_config_included': True}))


if __name__ == '__main__':
    main()
