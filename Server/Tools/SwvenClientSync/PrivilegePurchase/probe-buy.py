"""Local disposable-role purchase probe. Run only after coordinated v62 deployment.

Actual new622 bytes pass through the production C# privilege codec, then the
existing local legacy Gate/GS. This does not automate/claim the rendered UI.
Only newly-created fixture accounts receive GM money; no existing role is used.
"""
import importlib.util
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('privilege_fixtures', HERE.parent / 'guild-social/probe.py')
fixtures = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fixtures)

def project(new):
    assembly = HERE / 'codec-probe/bin/Release/net8.0/Probe.dll'
    out = subprocess.run(['dotnet', str(assembly), new.hex()], check=True, capture_output=True, text=True)
    old = bytes.fromhex(out.stdout.strip())
    assert old == struct.pack('<HBB', 613, 7, 1), old.hex()
    return old

def extract(events):
    result = {'messages': [], 'titles_minutes': [], 'state': None, 'errors': []}
    for op, p in events:
        if op == 907 and len(p) >= 25 and struct.unpack_from('<H', p, 4)[0] == 322:
            result['state'] = {'type': p[7], 'start': fixtures.number(p, 8), 'record': fixtures.number(p, 12)}
        elif op == 213 and len(p) == 7 and p[2] == 147:
            result['titles_minutes'].append(struct.unpack_from('<i', p, 3)[0])
        elif op == 24 and len(p) >= 6:
            for pos in range(6, 6 + p[5] * 5, 5):
                if p[pos] == 147:
                    result['titles_minutes'].append(struct.unpack_from('<i', p, pos + 1)[0])
        elif op == 541 and len(p) >= 23 and p[12] == 3:
            result['messages'].append(p[20:].split(b'\0', 1)[0].decode('utf-8', 'replace'))
        elif op == 514 and len(p) >= 6:
            result['errors'].append(fixtures.number(p, 2))
    return result

def purchase(client, old):
    mark = len(client.received)
    client.game.send(old)
    client.drain(1)
    return extract(client.received[mark:])

def main():
    report = {'completed': False, 'own_disposable_role_only': True, 'remote_used': False,
              'gui_verified': False, 'codec_source': 'SwvenPrivilegeCodec.cs', 'checks': {}}
    client = fixtures.Probe('pv')
    try:
        old = project(struct.pack('<HBB', 622, 10, 1))
        report['wire'] = {'new_clear': '6E020A01', 'legacy_clear': old.hex().upper()}
        client.start()
        report['created_role'] = client.role
        before = fixtures.balances(client).get(4, 0)
        assert before == 0, ('unexpected new fixture wallet', before)
        failed = purchase(client, old)
        assert fixtures.balances(client).get(4, 0) == before
        assert any('元宝不足' in text for text in failed['messages']), failed
        assert not failed['state'] or failed['state']['type'] == 0, failed
        report['checks']['insufficient_no_charge'] = failed
        fixtures.gm(client, 'addmoney 4 57600')
        assert fixtures.balances(client)[4] == 57600
        bought = purchase(client, old)
        assert fixtures.balances(client)[4] == 28800
        assert bought['state'] and bought['state']['type'] == 7, bought
        assert any(10079 <= value <= 10080 for value in bought['titles_minutes']), bought
        assert any('288' in text and '有效期至' in text for text in bought['messages']), bought
        report['checks']['buy_28800_week_title_real_expiry_receipt'] = bought
        renewed = purchase(client, old)
        assert fixtures.balances(client)[4] == 0
        assert renewed['state'] == bought['state'], (bought, renewed)
        assert any(20158 <= value <= 20160 for value in renewed['titles_minutes']), renewed
        report['checks']['renew_28800_preserve_start_and_claims'] = renewed
        client.save()
        mark = len(client.received)
        client.enter()
        client.in_world = True
        client.drain(1)
        restored = extract(client.received[mark:])
        assert fixtures.balances(client)[4] == 0
        assert restored['state'] == bought['state'], restored
        assert any(20157 <= value <= 20160 for value in restored['titles_minutes']), restored
        report['checks']['normal_save_reenter_persists_balance_state_title'] = restored
        failed = purchase(client, old)
        assert fixtures.balances(client)[4] == 0
        assert any('元宝不足' in text for text in failed['messages']), failed
        report['checks']['second_insufficient_no_charge'] = failed
        report['completed'] = True
    except Exception as exc:
        report['failure'] = repr(exc)
    finally:
        report['cleanup'] = client.close()
        (HERE / 'probe-buy-result.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', 'utf-8')
    print(json.dumps(report, ensure_ascii=True))
    return 0 if report['completed'] else 1

if __name__ == '__main__':
    raise SystemExit(main())
