"""Idempotent isolated candidate for the four verified Rogue condition switches."""
from pathlib import Path
import argparse
import hashlib
import json
from native_config import read_table, write_table


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--setting', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    assert args.setting.resolve() != args.out.resolve(), 'Use an isolated output directory'
    path = args.setting / 'spell.txt'
    header, rows, encoding = read_table(path)
    changes = []
    for row in rows:
        if len(row) != len(header):
            continue
        data = dict(zip(header, row))
        sid = data['SpellCommonAttribute.ID']
        if sid not in ('1533', '1538', '1545', '1547'):
            continue
        assert data['SpellCommonAttribute.CastType'] in ('1', '4')
        assert int(data.get('SpellCommonAttribute.ItemCostCount') or 0) == 0
        before = {}
        for key, value in [('CastType', '4'), ('HardTime', '0'), ('WalkDelayTime', '0'), ('RunDelayTime', '0')]:
            index = header.index('SpellCommonAttribute.' + key)
            before[key] = row[index]
            row[index] = value
        changes.append({'id': int(sid), 'rune': int(data['SpellCommonAttribute.RuneSlotID'] or 0), 'before': before})
    assert len(changes) == 18
    args.out.mkdir(parents=True, exist_ok=True)
    write_table(args.out / 'spell.txt', header, rows, encoding)
    report = {'input_sha256': {'spell.txt': hashlib.sha256(path.read_bytes()).hexdigest()},
              'changes': changes, 'native_cast_type': 4, 'deployment_performed': False}
    (args.out / 'manifest.json').write_text(json.dumps(report, indent=2), encoding='utf8')


if __name__ == '__main__':
    main()
