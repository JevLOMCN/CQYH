"""Stage client-only mount records; never deploy or access a player database."""
import argparse
import csv
import hashlib
import io
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'WsSettingsSync'))
import ws_settings_sync as crypto

IDS = ('39144', '3920100', '3920101')


def rows(text):
    parsed = list(csv.reader(io.StringIO(text), delimiter='\t'))
    header = parsed[0]
    return header, {r[0]: r for r in parsed[1:] if r and r[0].isdigit()}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--client-config', type=Path, required=True)
    p.add_argument('--server-item', type=Path, required=True)
    p.add_argument('--keys', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    a = p.parse_args()
    keys = crypto.load_tables(a.keys, None)
    inverse = [bytes(row.index(i) for i in range(256)) for row in keys]
    fast_text, _, _ = crypto.source_text((a.client_config / 'item_fast.txt').read_bytes(), keys)
    header, fast = rows(fast_text)
    assert len(header) == 55 and len(fast['39144']) == 55
    template = dict(zip(header, fast['39144']))
    server_text, _, _ = crypto.source_text(a.server_item.read_bytes(), keys)
    server_header, server = rows(server_text)
    replacements = {'39144': fast['39144']}
    for ident in IDS[1:]:
        assert len(server[ident]) == len(server_header)
        source = dict(zip(server_header, server[ident]))
        assert source['Script'] == 'ActivateMountCommon'
        record = {h: source.get(h, template[h]) for h in header}
        assert record['ID'] == ident and record['RequireLevel'] == '30'
        assert record['DurType'] == 'DURTYPE_STACK' and record['BindType'] == '0'
        assert record['DisplayIcon'].startswith("Texture2D'")
        replacements[ident] = [record[h] for h in header]

    dest = a.output / 'MMOGame' / 'Config'
    dest.mkdir(parents=True, exist_ok=True)
    manifest = {'scope': 'client-only', 'deployed': False, 'player_data_modified': False,
                'server_restart_required': False, 'ids': IDS, 'files': {}}
    for name in ('item.txt', 'item_fast.txt'):
        original = (a.client_config / name).read_bytes()
        text, encoding, mode = crypto.source_text(original, keys)
        current_header, original_rows = rows(text)
        assert current_header == header
        lines = text.splitlines(keepends=True)
        seen = set()
        output = []
        for line in lines:
            row = next(csv.reader([line], delimiter='\t'))
            if row and row[0] in replacements:
                ident = row[0]
                assert ident not in seen
                seen.add(ident)
                ending = '\r\n' if line.endswith('\r\n') else '\n' if line.endswith('\n') else ''
                output.append('\t'.join(replacements[ident]) + ending)
            else:
                output.append(line)
        missing = [ident for ident in IDS if ident not in seen]
        if missing and output and not output[-1].endswith(('\n', '\r')):
            output[-1] += '\r\n'
        output.extend('\t'.join(replacements[ident]) + '\r\n' for ident in missing)
        candidate_text = ''.join(output)
        new_header, new_rows = rows(candidate_text)
        assert new_header == header
        assert all(new_rows[k] == v for k, v in original_rows.items() if k not in IDS)
        assert all(new_rows[k] == replacements[k] and len(new_rows[k]) == 55 for k in IDS)
        assert set(new_rows) == set(original_rows) | set(IDS)
        # All non-target source lines, including unrelated pre-existing defects, stay byte-identical.
        untouched = lambda s: [line for line in s.splitlines(keepends=True)
                                if line.split('\t', 1)[0] not in IDS]
        assert untouched(text) == untouched(candidate_text)
        plain = candidate_text.encode(encoding)
        candidate = crypto.decrypt(plain, inverse) if mode == 'ws-positional' else plain
        verified, verified_encoding, verified_mode = crypto.source_text(candidate, keys)
        assert (verified, verified_encoding, verified_mode) == (candidate_text, encoding, mode)
        (dest / name).write_bytes(candidate)
        manifest['files'][name] = {
            'before_sha256': hashlib.sha256(original).hexdigest(),
            'after_sha256': hashlib.sha256(candidate).hexdigest(),
            'encoding': encoding, 'encryption': mode,
            'added_ids': missing, 'replaced_ids': sorted(seen),
            'unrelated_rows_preserved': len(original_rows) - len(seen),
            'preexisting_non_target_bad_rows': [k for k, v in new_rows.items()
                                             if k not in IDS and len(v) != len(header)],
            'roundtrip_verified': True}
    manifest['records'] = {k: dict(zip(header, replacements[k])) for k in IDS}
    (a.output / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
    print(json.dumps(manifest['files'], ensure_ascii=False, indent=2))


if __name__ == '__main__':
    main()
