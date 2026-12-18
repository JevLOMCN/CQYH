import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = Path('D:/1.05/1.05CQYH/CQYH')
sources = [
    'Server/NewServer/inc/gameworld/ws_privilege_price_policy.h',
    'Server/NewServer/inc/gameworld/ws_privilege_runtime.h',
    'Server/NewServer/src/gameworld/object/ws_privilege_runtime.cpp',
    'Server/NewServer/src/gameworld/message/ws_privilege_handler.cpp',
    'Server/Tools/SwvenClientSync/IntegratedRuntime/SwvenPrivilegeCodec.cs',
    'Server/Tools/RealmConsole/src/CqyhConsole/Core/PrivilegePrice.cs',
    'Server/Tools/RealmConsole/tests/CqyhConsole.Tests/PrivilegePriceTests.cs',
]
def digest(path):
    return {'path': str(path), 'bytes': path.stat().st_size, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest().upper()}

manifest = {
    'candidate': 'v62-privilege',
    'source': [digest(REPO / p) for p in sources],
    'artifacts': [digest(HERE / p) for p in ['production/ws_privilege_runtime.obj',
                  'production/ws_privilege_handler.obj', 'candidate/ws_privilege_price.txt',
                  'console-publish/开区管理控制台.exe']],
    'config': json.loads((HERE / 'CONFIG_CANDIDATE_MANIFEST.json').read_text('utf-8-sig')),
    'wire': {'new622_4bytes': '6E020A01', 'legacy613_4bytes': '65020701', 'gate_native': '511/sub613/type7/count1'},
    'units': {'ui_whole_yuanbao': 288, 'wallet_debit': 28800, 'valid_days': 7},
    'checks': {'production_buy': 43, 'production_gate_decode': 26, 'codec': 65547, 'console_probe': 13, 'official_console_xunit': 21},
    'no_native_purchase_hook': True, 'no_private912': True, 'no_gate_source_change': True,
    'no_existing_player_mutation': True, 'deployed_by_this_agent': False, 'gui_verified': False,
    'live_probe': {'script': str(HERE / 'probe-buy.py'), 'executed': False, 'requires': 'coordinated v62 deployment and runtime price288/days7'},
    'known_remaining_issue': 'Native monthly panel calendar uses start+30days, including after renew. Real server7day/title expiry and explicit success receipt are authoritative; native calendar awaits independent v63 adaptation.'
}
(HERE / 'PRIVILEGE_CANDIDATE_MANIFEST.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', 'utf-8')
print(json.dumps({'manifest': str(HERE / 'PRIVILEGE_CANDIDATE_MANIFEST.json'), 'artifacts': manifest['artifacts']}, ensure_ascii=True))
