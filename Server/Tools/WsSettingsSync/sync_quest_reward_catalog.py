"""Stage missing quest-selected item templates from decoded official 1.05 data.

Existing client records, columns, quest files, script packages and skill graphs
are never changed. Inputs require externally supplied WS positional tables.
"""
import argparse
import hashlib
import json
from pathlib import Path
import ws_settings_sync as crypto

REWARD_ITEMS = ('37001', '37005', '37014', '37015')

def digest(raw):
    return hashlib.sha256(raw).hexdigest().upper()

def stage(client, official, output, keys):
    client, official, output = map(Path, (client, official, output))
    crypto.reject_overlap(output.resolve(), [client.resolve(), official.resolve()])
    output.mkdir(parents=True, exist_ok=True)
    tables = crypto.load_tables(Path(keys), None)
    inverse = [bytes(row.index(i) for i in range(256)) for row in tables]
    report = {'target_items': list(REWARD_ITEMS), 'tables': {}, 'deployed': False,
              'quest_arrays_changed': False, 'skill_graphs_changed': False}
    for name in ('item.txt', 'item_fast.txt'):
        raw = (client/name).read_bytes()
        text, encoding, mode = crypto.source_text(raw, tables)
        current = crypto.parse_table(text)
        original_rows = [row[:] for row in current.rows]
        key = current.headers.index('ID')
        existing = {row[key] for row in current.rows}
        official_raw = (official/name).read_bytes()
        source = crypto.parse_table(crypto.decode_text(official_raw)[0])
        source_key = source.headers.index('ID')
        additions = []
        for identifier in REWARD_ITEMS:
            if identifier in existing:
                continue  # Preserve an already restored or customized template.
            matches = [row for row in source.rows if row[source_key] == identifier]
            if len(matches) != 1:
                raise ValueError('Official template missing/ambiguous: '+identifier)
            row = dict(zip(source.headers, matches[0]))
            missing = [field for field in current.headers if field not in row]
            if missing:
                raise ValueError('Official row lacks current client columns: '+','.join(missing))
            if row['RequireClass'] != 'clsSorcerer' or row['RequireGender'] != '0':
                raise ValueError('Unexpected official reward class/gender')
            current.rows.append([row[field] for field in current.headers])
            additions.append({'id': identifier, 'name': row['Name'], 'type': row['Type'],
                              'require_class': row['RequireClass'], 'spell_id': row['SpellID']})
        plain = crypto.serialize(current, encoding)
        candidate = crypto.decrypt(plain, inverse) if mode == 'ws-positional' else plain
        decoded = crypto.source_text(candidate, tables)[0]
        verified = crypto.parse_table(decoded)
        if verified.headers != current.headers or verified.preamble != current.preamble or verified.rows != current.rows:
            raise ValueError('Schema/row encryption roundtrip failed')
        if verified.rows[:len(original_rows)] != original_rows:
            raise ValueError('Existing client rows changed')
        (output/name).write_bytes(candidate)
        report['tables'][name] = {'source_sha256': digest(raw), 'official_sha256': digest(official_raw),
                                 'candidate_sha256': digest(candidate), 'added': additions,
                                 'existing_rows_preserved': len(original_rows),
                                 'same_schema': True, 'encryption_roundtrip': True}
    (output/'manifest.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    return report

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('client','official','output','keys'):
        parser.add_argument('--'+name, required=True)
    args = parser.parse_args()
    report = stage(args.client,args.official,args.output,args.keys)
    print(json.dumps({name: item['added'] for name,item in report['tables'].items()}, ensure_ascii=False))
