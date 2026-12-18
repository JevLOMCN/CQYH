"""Bind the generated WS link mapping to actual selected client/native assets."""
from pathlib import Path
import hashlib

GLOBAL_MAP_SHA = 'D23A5606C60CB32EC2C8E8D6E8AB48FC3E87DFCFED9DAB114B16C1573EBF062F'
NATIVE_SHA = '287E9614659FCEEA53764A76570A98DC3103F6F6609C13D212C2F2EEA188F386'
# Deployment carries the exact source asset as a read-only provenance copy.
# A game server must not require the developer's client installation or D:.
CLIENT_GLOBAL_MAP = Path('reference/GlobalMapsInfos.upk')

def validate(runtime):
    runtime=Path(runtime)
    for path,wanted in ((runtime/CLIENT_GLOBAL_MAP,GLOBAL_MAP_SHA),(runtime/'bin/commonconfig/scene/teleports.bin',NATIVE_SHA)):
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest().upper()!=wanted:
            raise RuntimeError('WS teleport source changed; regenerate and review scene-scoped link mapping: '+str(path))
    text=(runtime/'bin/ws-teleport-link-map.txt').read_text(encoding='ascii')
    if '# GlobalMapsInfosSha256='+GLOBAL_MAP_SHA not in text or '# TeleportsSha256='+NATIVE_SHA not in text:
        raise RuntimeError('WS teleport mapping provenance mismatch')
    # Gate additionally validates every row/duplicate/range and both hashes.
