"""Verify the staged NPC-only byte changes against the original native files."""

import argparse
from collections import Counter
import json
from pathlib import Path
import struct

from stage_world_npcs import rows, sha, table
from verify_world_npcs import blocks


def single_records(body):
    size = struct.unpack_from('<i', body)[0]
    assert 0 <= size < 1024 and len(body) == 4 + size * 148
    records = {}
    for i in range(size):
        record = body[4 + i * 148:4 + (i + 1) * 148]
        identity = struct.unpack_from('<i', record, 4)[0]
        assert 0 <= identity < 1024 and identity not in records
        records[identity] = record
    return records


def verify(candidate, original):
    manifest = json.loads((candidate / 'MANIFEST.json').read_text('utf-8'))
    expected = [row for row in manifest['entries'] if row['status'] in ('added', 'repositioned')]
    matched = set()
    files = manifest['files']
    maps = manifest['maps']
    assert len({row['relative'] for row in files}) == len(files)
    assert len(manifest['entries']) == sum(row['actor_types'].get('4', 0) for row in maps)
    assert Counter(row['status'] for row in manifest['entries']) == manifest['summary']
    volumes = Counter()
    for map_data in maps:
        for kind, metadata in map_data['sidecars'].items():
            volumes[kind] += 1
            assert metadata['entries'] >= 0 and len(metadata['sha256']) == 64
    assert len(volumes) == 4
    for path, digest in manifest['source_inputs'].items():
        assert sha(Path(path).read_bytes()) == digest, path
    expected_templates = set(map(str, manifest['tables_added']))
    source_table, source_npcs = rows(original / 'setting/npc.txt')
    staged_npc_file = candidate / 'commonconfig/setting/npc.txt'
    ai_table = table(original / 'setting/new_ai.txt')
    ai_ids = {row[ai_table['headers'].index('AIID')] for row in ai_table['rows']}
    final_npcs = source_npcs
    if staged_npc_file.exists():
        target_table, final_npcs = rows(staged_npc_file)
        assert target_table['badRows'] == source_table['badRows']
        assert final_npcs.keys() - source_npcs.keys() == expected_templates
        assert all(final_npcs[tpl] == source_npcs[tpl] for tpl in source_npcs)
        for tpl in expected_templates:
            row = final_npcs[tpl]
            assert row['ClientTemplateID'] == tpl and row['ActorType'] == '4'
            assert row['Pattern'] == '100' and row['Invincible'] == '1'
            assert row['AIData'] in ai_ids and int(row['AIData']) > 0
    else:
        assert not expected_templates

    for file in files:
        relative = Path(file['relative'])
        before = (original / relative).read_bytes()
        after = (candidate / 'commonconfig' / relative).read_bytes()
        assert sha(before) == file['before'] and sha(after) == file['after']
        if relative.suffix != '.scn':
            assert relative.as_posix() == 'setting/npc.txt' and after.startswith(before)
            continue
        base, staged = dict(blocks(before)), dict(blocks(after))
        assert base.keys() == staged.keys() and all(base[k] == staged[k] for k in base if k != 1)
        old, new = single_records(base[1]), single_records(staged[1])
        assert not (old.keys() - new.keys())
        for identity, record in new.items():
            if old.get(identity) == record:
                continue
            tpl = struct.unpack_from('<i', record)[0]
            choices = [row for row in expected if row['native_id'] == identity and row['template'] == tpl and
                       row['config'].casefold().replace('mir_', 'mir', 1) == relative.stem.casefold().replace('mir_', 'mir', 1)]
            assert len(choices) == 1, (relative, tpl, identity)
            match = choices[0]
            assert tuple(v / 1024 for v in struct.unpack_from('<3i', record, 16)) == tuple(match['target_native_cm'])
            assert match['packed_auto'] == 1 and struct.unpack_from('<i', record, 60)[0] == 1
            assert str(tpl) in final_npcs
            if identity in old:
                assert match['status'] == 'repositioned'
                assert record[:16] == old[identity][:16] and record[28:] == old[identity][28:]
            else:
                assert match['status'] == 'added'
                assert struct.unpack_from('<H', record, 30)[0] == match['rotates'] < 8192
                assert str(struct.unpack_from('<i', record, 44)[0]) == str(match['native_ai']) in ai_ids
            matched.add((match['scene'], tpl, identity))
    assert len(matched) == len(expected)
    assert not any((scene == 147 and tpl in (6493, 7119)) for scene, tpl, _ in matched)
    result = dict(files=len(files), additions=sum(r['status'] == 'added' for r in expected),
                  relocations=sum(r['status'] == 'repositioned' for r in expected), maps=len(maps),
                  npc_records=len(manifest['entries']), sidecars=volumes, other_scn_blocks_unchanged=True,
                  native_inactive_records_unchanged=True, runtime_spawn_verified=False)
    (candidate / 'VERIFICATION.json').write_text(json.dumps(result, indent=2), 'utf-8')
    print(json.dumps(result))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('original', type=Path)
    args = parser.parse_args()
    verify(args.candidate, args.original)
