from pathlib import Path
import hashlib, json, sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1].parent / 'WsSettingsSync'))
import ws_settings_sync as crypto

keys = Path(r'D:\客户端加解密\keys\ws_pos_tables.bin')
assert keys.exists(), keys
tables = crypto.load_tables(keys, None)
inverse = [bytes(row.index(i) for i in range(256)) for row in tables]

src = Path(r'D:\WSCY\title.txt')
raw = src.read_bytes()
text, enc, kind = crypto.source_text(raw, tables)
lines = text.splitlines()
header = lines[0]
body_start = 1
preamble = []
if len(lines) > 1 and sum(v in {'Both', 'Client', 'Server', 'N/A'} for v in lines[1].split('\t')) >= 2:
    preamble = [lines[1]]
    body_start = 2
keep = []
for ln in lines[body_start:]:
    if not ln.strip():
        continue
    cols = ln.split('\t')
    if cols and cols[0] == '147':
        keep.append(ln)
assert keep, 'title 147 missing'
out_lines = [header] + preamble + keep
plain = ('\r\n'.join(out_lines) + '\r\n').encode('utf-16')
encrypted = crypto.decrypt(plain, inverse)
stage = Path(__file__).resolve().parent / 'title-only-mafa'
stage.mkdir(exist_ok=True)
(stage / 'title.plaintext.txt').write_bytes(plain)
(stage / 'title.encrypted.txt').write_bytes(encrypted)
back, _, back_kind = crypto.source_text(encrypted, tables)
assert '147\t' in back
manifest = {
    'kept_ids': [147],
    'source': str(src),
    'source_kind': kind,
    'plain_sha256': hashlib.sha256(plain).hexdigest(),
    'encrypted_sha256': hashlib.sha256(encrypted).hexdigest(),
    'row_count': len(keep),
    'roundtrip_kind': back_kind,
}
(stage / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
print(json.dumps(manifest, ensure_ascii=False))
