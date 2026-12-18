"""Add geometry-verified current-client links that exhausted legacy portal IDs."""
from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
import struct

from stage_portals import Terrain, parse_gmi, sha


POINT_PER_CM = 1024
GRID_WIDTH = 128 * POINT_PER_CM
HEIGHT_TOLERANCE = 256


def is_on_floor(ground):
    return ground.get('present') and not ground['blocked'] and abs(ground['z'] - ground['groundHeight']) <= HEIGHT_TOLERANCE


def accessible_cells(terrain, source, radius):
    """Require a walkable approach inside the authored disc at the authored height."""
    x, y, z = source
    cells = {}
    for gx in range((x - radius) // GRID_WIDTH, (x + radius) // GRID_WIDTH + 1):
        for gy in range((y - radius) // GRID_WIDTH, (y + radius) // GRID_WIDTH + 1):
            cx = gx * GRID_WIDTH + GRID_WIDTH // 2
            cy = gy * GRID_WIDTH + GRID_WIDTH // 2
            if (cx - x) ** 2 + (cy - y) ** 2 > radius ** 2:
                continue
            ground = terrain.sample((cx, cy, z))
            if is_on_floor(ground):
                cells[gx, gy] = (cx, cy, ground['groundHeight'] * POINT_PER_CM)
    # Two adjacent compatible cells avoid enabling an isolated walkable tile.
    return [point for (gx, gy), point in cells.items()
            if any(neighbor in cells and abs(cells[neighbor][2] - point[2]) <= 64 * POINT_PER_CM
                   for neighbor in ((gx-1, gy), (gx+1, gy), (gx, gy-1), (gx, gy+1)))]


def stage(common, index, audit, export, out, followup=False):
    portal = common / 'scene/teleports.bin'
    old = portal.read_bytes()
    old_count, = struct.unpack_from('<i', old)
    records = list(struct.iter_unpack('<12i', old[4:]))
    used = {(row[1], row[0]) for row in records}
    if len(used) != old_count or len(records) != old_count:
        raise ValueError('Invalid native point count or duplicate identity')
    source_hash, maps, client_rows = parse_gmi(export)
    source_map = {(maps[row['fromMap']]['id'], row['clientLink']): row
                  for row in client_rows if row['fromMap'] in maps}
    headers = [f'# GlobalMapsInfosSha256={source_hash}', f'# TeleportsSha256={sha(old)}']
    index_lines = index.read_text(encoding='ascii').splitlines()
    if index_lines[:3] != ['# WS_TELEPORT_LINK_MAP_V1', *headers]:
        raise ValueError('Input portal map is from another game data baseline')
    mapping = {}
    for line in index_lines[3:]:
        if line and not line.startswith('#'):
            scene, link, origin = map(int, line.split('\t'))
            if (scene, link) in mapping or (scene, origin) not in used:
                raise ValueError(f'Invalid client link: {line}')
            mapping[scene, link] = origin
    old_mapping = mapping.copy()
    report = json.loads(audit.read_text(encoding='utf-8-sig'))
    audited_hashes = [report['source_sha'], report['new_sha']] if followup else report['source_hashes']
    if audited_hashes != [source_hash, sha(old)]:
        raise ValueError('Geometry audit is from another portal data baseline')

    appended, deferred, terrains = [], [], {}
    def terrain(name):
        if name not in terrains:
            terrains[name] = Terrain(common / 'scene' / name / (name + '.phx'))
        return terrains[name]

    for row in report['deferred']:
        scene, link, target = row['scene'], row['clientLink'], row['targetScene']
        if not followup and row['reason'] != 'No native ID capacity or invalid radius':
            deferred.append(row)
            continue
        source = source_map.get((scene, link))
        if not source or source['invalid'] or (scene, link) in mapping:
            raise ValueError(f'Client link unavailable or already mapped: {scene}, {link}')
        for field in ('fromMap', 'toMap', 'source', 'target', 'radius', 'targetRadius', 'yaw'):
            if row[field] != source[field]:
                raise ValueError(f'Client link changed: {scene}, {link}, {field}')
        if maps[source['toMap']]['id'] != target or source['radius'] <= 0:
            raise ValueError(f'Invalid client link destination or radius: {scene}, {link}')

        origin_terrain = terrain(source['fromMap'])
        destination_ground = terrain(source['toMap']).sample(source['target'])
        if followup:
            approach = accessible_cells(origin_terrain, source['source'], source['radius'])
            if not is_on_floor(destination_ground) or not approach:
                deferred.append(dict(row, approachCells=len(approach)))
                continue
        else:
            approach = []
            if not is_on_floor(origin_terrain.sample(source['source'])):
                deferred.append(dict(row, reason=f'Native ground check failed in {source["fromMap"]}'))
                continue
            if not is_on_floor(destination_ground):
                deferred.append(dict(row, reason=f'Native ground check failed in {source["toMap"]}'))
                continue

        identifier = next((i for i in range(128, 512) if (scene, i) not in used), None)
        if identifier is None:
            raise ValueError(f'Extended native point IDs exhausted in scene {scene}')
        record = (identifier, scene, source['radius'], *source['source'], target, *source['target'],
                  source['yaw'], source['targetRadius'])
        appended.append((link, record, approach))
        used.add((scene, identifier))
        mapping[scene, link] = identifier

    result = struct.pack('<i', old_count + len(appended)) + old[4:]
    result += b''.join(struct.pack('<12i', *row) for _, row, _ in appended)
    assert result[4:len(old)] == old[4:] and all(mapping[k] == v for k, v in old_mapping.items())
    lines = [index_lines[0], headers[0], f'# TeleportsSha256={sha(result)}', index_lines[3]]
    lines.extend(f'{scene}\t{link}\t{native}' for (scene, link), native in sorted(mapping.items()))
    out.mkdir(parents=True, exist_ok=True)
    (out / portal.name).write_bytes(result)
    (out / index.name).write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))
    summary = {'old_sha': sha(old), 'new_sha': sha(result), 'source_sha': source_hash, 'preserved_native': old_count,
               'preserved_client': len(old_mapping),
               'added': [{'link': link, 'record': row, 'approachCells': approach} for link, row, approach in appended],
               'deferred': deferred}
    (out / 'manifest.json').write_text(json.dumps(summary, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f'{len(appended)} portals added across {Counter(row[1] for _, row, _ in appended)}, {len(deferred)} deferred')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    for name in ('common', 'index', 'audit', 'export', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--followup', action='store_true')
    args = parser.parse_args()
    stage(args.common, args.index, args.audit, args.export, args.out, args.followup)
