"""Local Release smoke on owned accounts, only while candidate owns all ports."""
import argparse
import importlib.util
import json
import secrets
import struct
import subprocess
import sys
import traceback
from pathlib import Path

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--runtime', type=Path, required=True)
ap.add_argument('--probe-source', type=Path, required=True)
ap.add_argument('--output', type=Path, required=True)
ap.add_argument('--window-confirmed', action='store_true')
args = ap.parse_args()
assert args.window_confirmed, 'Explicit serialized candidate window required'
runtime = args.runtime.resolve()
settings = (runtime / 'my.ini').read_text(encoding='utf-8-sig')
data_paths = [line.split('=', 1)[1].strip().strip('"') for line in settings.splitlines()
              if line.strip().lower().startswith('datadir=')]
assert len(data_paths) == 1 and Path(data_paths[0]).resolve().is_relative_to(runtime.parent), \
    'Smoke requires a database copy inside this isolated release directory'
spec = importlib.util.spec_from_file_location('release_control', runtime / 'control.py')
control = importlib.util.module_from_spec(spec)
spec.loader.exec_module(control)
state = control.load()
for service in control.CORE:
    record = state['processes'][service]
    actual = control.identity(record['pid'])
    assert actual and Path(actual['path']).is_relative_to(runtime), (service, 'Wrong binary owner')
port_owners = {}
for port, service in ((33360, 'mysql'), (18701, 'gateserver')):
    expected = state['processes'][service]
    listener = control.listener(port)
    actual = control.identity(listener) if listener else None
    assert actual and Path(actual['path']).resolve() == Path(expected['identity']['path']).resolve(), \
        (port, 'Wrong listener image')
    if listener != expected['pid']:
        # Windows mysqld keeps a launcher process and a child listener. Require
        # both the exact candidate image and the verified recorded parent.
        assert service == 'mysql', (port, 'Unexpected listener child')
        command = f"(Get-CimInstance Win32_Process -Filter 'ProcessId = {int(listener)}').ParentProcessId"
        parent = int(subprocess.check_output(['powershell.exe', '-NoProfile', '-Command', command],
                                            text=True, timeout=15).strip())
        assert parent == expected['pid'], (port, 'Listener is not owned child')
    port_owners[str(port)] = {'listener_pid': listener, 'launcher_pid': expected['pid']}
sys.path.insert(0, str(args.probe_source.resolve()))
from probe_ws_functional_chain import Client

original = secrets.token_hex
secrets.token_hex = lambda n: ('%06d' % secrets.randbelow(1000000)) if n == 3 else original(n)
report = {'success': False, 'gui_verified': False, 'owned_disposable_role_only': True,
          'runtime': str(runtime), 'class_id': 0, 'database_copy': True,
          'port_owners': port_owners}
client = None
try:
    client = Client('rl', class_id=0)
    report.update(role=client.role, scene=client.scene, initial_position=client.position)
    assert client.scene and client.position
    client.game.send(struct.pack('<H', 530))
    reply = client.wait(543, seconds=15)
    assert reply is not None, 'Manage line request missing'
    report['manage_route_reply'] = True
    client.game.send(struct.pack('<HI', 10, client.role))
    assert client.wait(1009, seconds=30) is not None, 'Normal logout missing'
    assert client.wait(1004, seconds=15) is not None, 'Role list missing after save'
    client.received.clear()
    client.enter()
    report['normal_save_reentry'] = True
    assert not client.errors, client.errors
    report['success'] = True
except Exception:
    report['error'] = traceback.format_exc()
finally:
    if client:
        try:
            if client.game:
                client.game.send(struct.pack('<HI', 10, client.role))
                assert client.wait(1009, seconds=30)
                assert client.wait(1004, seconds=15)
            client.close()
            report['normal_cleanup'] = True
        except Exception:
            report['success'] = False
            report['cleanup_error'] = traceback.format_exc()
    args.output.write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(json.dumps(report))
sys.exit(0 if report['success'] else 1)
