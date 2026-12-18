"""Repair active client links mapped to the native ID denied by OnTeleport."""

from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
import struct

from stage_extended_portals import accessible_cells, is_on_floor
from stage_portals import Terrain, parse_gmi, sha, table


RESERVED_ORIGIN = 20
PORTAL_TABLE = Path('bin/commonconfig/scene/teleports.bin')
LINK_INDEX = Path('bin/ws-teleport-link-map.txt')
INDEX_VALIDATOR = Path('teleport_link_index.py')


def stage(runtime, gmi, out):
    original = (runtime / PORTAL_TABLE).read_bytes()
    count, = struct.unpack_from('<i', original)
    records = {(row[1], row[0]): row for row in struct.iter_unpack('<12i', original[4:])}
    if count != len(records):
        raise ValueError('Invalid count or duplicate native teleport identity')
    index = (runtime / LINK_INDEX).read_text(encoding='ascii').splitlines()
    gmi_hash, maps, authored_links = parse_gmi(gmi)
    if index[:3] != ['# WS_TELEPORT_LINK_MAP_V1', f'# GlobalMapsInfosSha256={gmi_hash}',
                     f'# TeleportsSha256={sha(original)}']:
        raise ValueError('Client export, native table and link index do not match')
    client_links = {}
    for line in index[4:]:
        if not line or line.startswith('#'):
            continue
        scene, link, native = map(int, line.split('\t'))
        if (scene, link) in client_links or (scene, native) not in records:
            raise ValueError(f'Invalid WS teleport link {scene}/{link}/{native}')
        client_links[scene, link] = native
    before_links = dict(client_links)
    scene_table = table(runtime / 'bin/commonconfig/setting/scene.txt')
    scene_config = {int(row['SceneID']): row['ConfigName'] for cells in scene_table['rows']
                    if (row := dict(zip(scene_table['headers'], cells)))['SceneID'].isdigit()}
    terrain = {}

    def terrain_for(scene):
        if scene not in terrain:
            key = scene_config[scene]
            terrain[scene] = Terrain(runtime / 'bin/commonconfig/scene' / key / (key + '.phx'))
        return terrain[scene]

    additions, changes = {}, []
    for (scene, link), old_id in sorted(client_links.items()):
        if old_id != RESERVED_ORIGIN:
            continue
        old = records[scene, old_id]
        matches = [item for item in authored_links if not item['invalid'] and item['clientLink'] == link
                   and maps.get(item['fromMap'], {}).get('id') == scene
                   and maps.get(item['toMap'], {}).get('id') == old[6]]
        if len(matches) != 1:
            raise ValueError(f'No unique valid client route {scene}/{link}')
        authored = matches[0]
        for actual, expected in ((old[3:6], authored['source']), (old[7:10], authored['target'])):
            if any(abs(a - b) > (2 if axis == 2 else 65) * 1024
                   for axis, (a, b) in enumerate(zip(actual, expected))):
                raise ValueError(f'Client and native route geometry disagree for {scene}/{link}')

        approach = accessible_cells(terrain_for(scene), old[3:6], old[2])
        arrival = terrain_for(old[6]).sample(old[7:10])
        if not approach or not is_on_floor(arrival):
            raise ValueError(f'No checked approach or arrival for {scene}/{link}')
        if scene not in additions:
            # Use an unused legacy ID so OnTeleport keeps exactly the same admission rules.
            new_id = next(i for i in range(1, 128)
                          if i != RESERVED_ORIGIN and (scene, i) not in records)
            additions[scene] = (new_id, *old[1:])
        alias = additions[scene]
        client_links[scene, link] = alias[0]
        changes.append({'scene': scene, 'clientLink': link, 'nativeBefore': old_id,
                        'nativeAfter': alias[0], 'geometry': old[1:],
                        'entry': authored['sourceName'], 'exit': authored['targetName'],
                        'standableSourceCells': len(approach), 'arrivalGround': arrival})

    if not changes:
        raise ValueError('The baseline has no link mapped to the denied native ID')
    payload = struct.pack('<i', count + len(additions)) + original[4:]
    payload += b''.join(struct.pack('<12i', *row) for row in additions.values())
    assert original[4:] == payload[4:len(original)]
    assert all(client_links[k] == v for k, v in before_links.items() if v != RESERVED_ORIGIN)
    assert RESERVED_ORIGIN not in client_links.values()
    new_sha = sha(payload)
    validator = (runtime / INDEX_VALIDATOR).read_bytes()
    old_sha = sha(original).encode('ascii')
    if validator.count(old_sha) != 1:
        raise ValueError('Start-up validator and installed portal table disagree')
    index[2] = '# TeleportsSha256=' + new_sha
    index = index[:4] + [f'{s}\t{k}\t{v}' for (s, k), v in sorted(client_links.items())]
    files = []
    for relative, data in (
        (PORTAL_TABLE, payload),
        (LINK_INDEX, ('\r\n'.join(index) + '\r\n').encode('ascii')),
        (INDEX_VALIDATOR, validator.replace(old_sha, new_sha.encode('ascii'))),
    ):
        target = out / 'runtime' / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        current = runtime / relative
        files.append({'relative': relative.as_posix(), 'candidate': str(target), 'target': str(current),
                      'before_sha256': sha(current.read_bytes()), 'sha256': sha(data)})
    report = {'files': files, 'changes': changes, 'nativeRecordsPreserved': count,
              'unchangedLinks': len(client_links) - len(changes),
              'scenes': dict(Counter(r['scene'] for r in changes)),
              'clientAssetSha256': gmi_hash, 'deploymentPerformed': False}
    (out / 'deployment-inputs.json').write_text(json.dumps(report, indent=2) + '\n', 'utf-8')
    print(f'{len(changes)} physical routes remapped. Preserved {count} native records.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    for option in ('runtime', 'gmi', 'out'):
        parser.add_argument('--' + option, type=Path, required=True)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=False)
    stage(args.runtime, args.gmi, args.out)
