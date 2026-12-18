"""Bind the generated WS link mapping to actual selected client/native assets."""
from pathlib import Path
import hashlib

GLOBAL_MAP_SHA = '1CA31FEF17D17C499FBD4FB95A5AE3356CFD7486A931C637011CD3C01FE35D38'
NATIVE_SHA = '10017B71C6B57A9E75C0300819DF98222EB27B8D19087BDF3279CBF8957A3FEA'
# Deployment carries the exact source asset as a read-only provenance copy.
# A game server must not require the developer's client installation or D:.
CLIENT_GLOBAL_MAP = Path('reference/GlobalMapsInfos.upk')

def validate(runtime):
    runtime=Path(runtime)
    for path,wanted in ((runtime/CLIENT_GLOBAL_MAP,GLOBAL_MAP_SHA),(runtime/'bin/commonconfig/scene/teleports.bin',NATIVE_SHA)):
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest().upper()!=wanted:
            actual=hashlib.sha256(path.read_bytes()).hexdigest().upper() if path.is_file() else 'MISSING'
            raise RuntimeError(f'WS teleport mismatch [2203] file={path} expected={wanted} actual={actual} validator={__file__}')
    text=(runtime/'bin/ws-teleport-link-map.txt').read_text(encoding='ascii')
    if '# GlobalMapsInfosSha256='+GLOBAL_MAP_SHA not in text or '# TeleportsSha256='+NATIVE_SHA not in text:
        raise RuntimeError('WS teleport mapping provenance mismatch')
    # Gate additionally validates every row/duplicate/range and both hashes.
