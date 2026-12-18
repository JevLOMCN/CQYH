"""Stage reviewed Green edition service NPC points on the current native scene layout."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
import json
import math
from pathlib import Path
import re
import struct

from stage_map_sidecar_npcs import (CELL, NEAR, overlay_rules, parse_sidecar, planar, point_cm,
                                   position, to_client, to_native, visible_name, volumes_at)
from stage_world_npcs import append_records, append_scn, rows, scn, sha, table
from stage_portals import Terrain, parse_gmi
from verify_world_npcs import blocks


# Reviewed ordinary service/quest NPCs. These points are checked again against all three
# exported assets; grouped, script-gated, hidden, summon and event objects cannot qualify.
SERVICE_POINTS = {
    102: (7001, 9658),
    127: (6864,),
    143: (4811, 6192, 6242, 6252, 6441, 6574, 6988, 7001, 9658),
    147: (4811, 6192, 6242, 6252, 6441, 6574, 6575, 6772, 6988, 7001, 9658),
    156: (6407,),
}
NEARBY_SERVICE_POINTS = {102: (6441, 6988), 143: (6575,)}
REPOSITION = {(147, 6772): 8}
NEARBY_SAME_FLOOR = {(102, 6441): (128, 0), (102, 6988): (128, 0),
                     (143, 6575): (128, 96), (156, 6407): (512, 0)}
SOURCE_NAMES = {102: 'MirPb05', 127: 'MirGd01', 143: 'Mir_Pb02',
                147: 'MirPb01', 156: 'Mir_Dg05_2'}
GREEN_MASK = 4
IDENTITY_FIELDS = ('Index', 'BodyType', 'NameID', 'Level', 'GroupID', 'Quality', 'IdentityName',
                   'IdentityIcon', 'NPCIcon', 'HUDDisplayIcon', 'ActorName', 'AvatarTemplate',
                   'FaceToActorWhenInteract', 'HideHUDName')


def unique(candidates, subject):
    if len(candidates) != 1:
        raise ValueError(f'Expected one {subject}, found {len(candidates)}')
    return candidates[0]


def data_rows(path, key, client=False):
    parsed = table(path, client)
    return {int(row[key]): row for line in parsed['rows']
            if (row := dict(zip(parsed['headers'], line)))[key].isdigit()}


def verify_classic_mask(client_scene, gmi_text):
    found = set()
    marker = r'HideInVersion=bHideNormal=false, bHideFast=false, bHideGreen=false, bHideClassic=true, bHideGreen2=false, .*?ServerMapID=(\d+)'
    for match in re.finditer(marker, gmi_text):
        scene = int(match[1])
        if scene in client_scene and client_scene[scene]['HideInVersion'] == '8':
            found.add(scene)
    if 102 not in found or len(found) < 20:
        raise ValueError('Green and Classic visibility provenance is incomplete')
    return sorted(found)


def standable(terrain, loc):
    sample = terrain.sample(tuple(round(value * 1024) for value in (*loc[:2], loc[2] + CELL)))
    if not sample.get('present') or sample['blocked']:
        return None
    return sample['groundHeight']


def safe_position(mid, tpl, authored_point, terrains, regions, points, portals, ignore=None):
    x, y, z = authored_point
    client_floor = standable(terrains[1], authored_point)
    if client_floor is None:
        raise ValueError(f'Client ground unavailable at {mid}/{tpl}')
    scope = volumes_at(to_client(x, y, z), regions)
    cell = lambda values: tuple(math.floor(value / CELL) for value in values[:2])
    occupied = {cell(point_cm(point)) for point in points if point['auto'] and point is not ignore
                and abs(point_cm(point)[2] - z) <= CELL and any(point['templates'])}

    def available_floor(pos, height_tolerance):
        left, right = (standable(layer, pos) for layer in terrains)
        center = tuple(axis * CELL + CELL // 2 for axis in cell(pos)) + (pos[2],)
        if (left is not None and left == right and abs(left - client_floor) <= height_tolerance
                and abs(z - left) <= CELL * 5 and cell(pos) not in occupied
                and volumes_at(to_client(*pos), regions) == scope
                and all(planar(center, portal['position']) > portal['radius'] + 64 for portal in portals)):
            return left
        return None

    if available_floor(authored_point, 0) is not None:
        return authored_point, client_floor, 0
    nearby = NEARBY_SAME_FLOOR.get((mid, tpl))
    if nearby is None:
        raise ValueError(f'Authored NPC point has no unoccupied shared ground: {mid}/{tpl}')
    limit, height_tolerance = nearby
    offsets = sorted((math.hypot(dx, dy), dx, dy)
                     for dx in range(-limit, limit + CELL, CELL)
                     for dy in range(-limit, limit + CELL, CELL)
                     if 0 < math.hypot(dx, dy) <= limit)
    for distance, dx, dy in offsets:
        candidate = (x + dx, y + dy, z)
        floor = available_floor(candidate, height_tolerance)
        if floor is not None:
            return (candidate[0], candidate[1], floor), floor, round(distance)
    raise ValueError(f'No neighboring shared ground at {mid}/{tpl}')


def make_record(template, identity, coord, direction, ai):
    if not 0 <= identity < 1024 or not 0 <= direction < 8192 or ai <= 0:
        raise ValueError(f'Invalid native spawn properties for {template}')
    record = bytearray(148)
    struct.pack_into('<ii', record, 0, template, identity)
    struct.pack_into('<iiiHH', record, 16, *(round(p * 1024) for p in coord), 0, direction)
    struct.pack_into('<i', record, 44, ai)
    struct.pack_into('<iiii', record, 60, 1, 1, 10000, 10000)
    return bytes(record)


def close_older_scheduled_duplicates(raw):
    """The new SCN owns these two points instead of the older time='0' timer."""
    entry = re.compile(rb"\{ closed = false, npc = \{ (6192|6772) \}, count = 1, time = '0', pos = \{"
                       rb"\s+\{ scene = 147, x = 39800, y = 54(?:700|900), z = 5000, range = 0 \},")
    output, count = entry.subn(lambda match: match[0].replace(b'closed = false', b'closed = true', 1), raw)
    if count != 2:
        raise ValueError('Expected precisely the two superseded Mongchon activity NPC points')
    return output


def stage(common, export, gmi, code, out, nearby_only=False):
    npc_path = common / 'setting/npc.txt'
    npc_table, native = rows(npc_path)
    _, client = rows(export / 'config/npc_green.txt', True)
    ai_table = data_rows(common / 'setting/new_ai.txt', 'AIID')
    scene_table = data_rows(common / 'setting/scene.txt', 'SceneID')
    client_scene = data_rows(export / 'config/scene.txt', 'SceneID', True)
    gmi_hash, maps, _ = parse_gmi(gmi)
    gmi_text = gmi.read_text('utf-8-sig')
    classic_evidence = verify_classic_mask(client_scene, gmi_text)
    overlays, suppressed = overlay_rules(code)
    default_ai = unique([ai for ai, row in ai_table.items()
                         if row['AIDescription'] == 'Swven authored ordinary NPC stationary'],
                        'existing stationary NPC AI')
    if any(ai_table[default_ai][key] != '0' for key in
           ('WalkSpeed', 'RunSpeed', 'WanderRange', 'LiveTime', 'DisappearOnTimeout')):
        raise ValueError('Stationary shared NPC AI no longer matches its purpose')
    static = native['6155']
    created, files, details = {}, [], []
    assets = export / 'native-world'
    records = re.compile(r'MapID=(\d+), TemplateID=(\d+), NpcDiplayName=(.*?), NpcType=EActorClassType\.EACT_NPC, '
                         r'NpcFuncType=(\d+), Position=X:([-\d.]+),Y:([-\d.]+),Z:([-\d.]+)')
    gmi_npcs = defaultdict(list)
    for match in records.finditer(gmi_text):
        gmi_npcs[int(match[1]), int(match[2])].append((match[3], tuple(map(float, match.group(5, 6, 7)))))

    def put(path, raw):
        relative = path.relative_to(common)
        candidate = out / 'commonconfig' / relative
        candidate.parent.mkdir(parents=True, exist_ok=True)
        candidate.write_bytes(raw)
        files.append({'relative': relative.as_posix(), 'candidate': str(candidate),
                      'target': str(path), 'before_sha256': sha(path.read_bytes()), 'sha256': sha(raw)})
        return candidate

    selected = NEARBY_SERVICE_POINTS if nearby_only else {
        mid: templates + NEARBY_SERVICE_POINTS.get(mid, ()) for mid, templates in SERVICE_POINTS.items()}
    for midpoint, templates in selected.items():
        native_key = scene_table[midpoint]['ConfigName']
        client_key = SOURCE_NAMES[midpoint]
        if maps[client_key]['id'] != midpoint:
            raise ValueError(f'Wrong GMI scene {client_key}')
        native_path = common / 'scene' / native_key / (native_key + '.scn')
        packed_path = assets / 'scene' / client_key / (client_key + '.scn')
        if not packed_path.is_file():
            packed_path = unique([p for p in (assets / 'scene').glob('*/*.scn')
                                  if p.stem.casefold() == client_key.casefold()], f'{client_key} SCN')
        native_raw, packed_raw = bytearray(native_path.read_bytes()), packed_path.read_bytes()
        points, packed = scn(native_path), scn(packed_path)
        used = {r['id'] for r in points + packed if r['kind'] == 'single'} | overlays[midpoint]
        sidecar_dir = assets / 'MapsGlobalInfo'
        sidecar = parse_sidecar(sidecar_dir / (client_key + '.npc'))
        regions = [(r.attrib['Name'], position(r.attrib['MinPos']), position(r.attrib['MaxPos']))
                   for r in parse_sidecar(sidecar_dir / (client_key + '.volume')) if r.tag == 'VolumeMapSize']
        portals = [{'position': to_native(*position(r.attrib['Position'])), 'radius': float(r.attrib['Radius'])}
                   for r in parse_sidecar(sidecar_dir / (client_key + '.teleport')) if r.tag == 'TeleportOrig']
        terrains = [Terrain(path.with_suffix('.phx')) for path in (native_path, packed_path)]
        adds = []
        for tpl in templates:
            if tpl in suppressed.get(midpoint, set()) or tpl in (6099, 6266, 6535, 6923, 7119, 7157, 7167):
                raise ValueError(f'Protected or dynamic NPC {(midpoint, tpl)}')
            meta = client[str(tpl)]
            if (meta['ActorType'] != '4' or int(meta['HideInVersion'] or 0) & GREEN_MASK
                    or int(meta['HideInExport'] or 0) or int(meta['HideHUDName'] or 0)):
                raise ValueError(f'NPC is not exported for Green {(midpoint, tpl)}')
            authored_positions = {(r.attrib['DisplayName'], position(r.attrib['Position'])) for r in sidecar
                                  if r.tag == 'NPC' and int(r.attrib['TemplateID']) == tpl and r.attrib['NpcType'] == '4'}
            name, source_pos = unique(list(authored_positions), f'authored NPC {(midpoint, tpl)}')
            if not any(n == name and math.dist(p, source_pos) <= 2 for n, p in gmi_npcs[midpoint, tpl]):
                raise ValueError(f'GMI does not confirm identity/position of {(midpoint, tpl)}')
            if not name or '鹏仔' in name:
                raise ValueError(f'Unsafe NPC display name for {(midpoint, tpl)}')
            source = to_native(*source_pos)
            authored = unique([r for r in packed if r['kind'] == 'single' and r['auto'] and r['templates'] == [tpl]
                               and planar(point_cm(r), source) <= NEAR], f'active SCN point {(midpoint, tpl)}')
            move = REPOSITION.get((midpoint, tpl))
            current = [r for r in points if tpl in r['templates']]
            old = unique([r for r in current if r['kind'] == 'single' and r['id'] == move and r['auto']],
                         f'existing point {(midpoint, move)}') if move is not None else None
            if current != ([old] if old else []):
                raise ValueError(f'NPC has an existing different native layout {(midpoint, tpl)}')
            for p in points:
                if p is old or not p['auto']:
                    continue
                for existing_id in p['templates']:
                    other = native.get(str(existing_id), {})
                    if other.get('ActorType') == '4' and visible_name(other.get('DisplayName', '')) == visible_name(name):
                        raise ValueError(f'NPC alias already exists on {midpoint}: {name}/{existing_id}')
            native_pos, floor, displacement = safe_position(midpoint, tpl, point_cm(authored), terrains,
                                                            regions, points, portals, ignore=old)
            native_meta = native.get(str(tpl))
            raw_ai = int((native_meta or {}).get('AIData') or 0)
            script = ai_table.get(raw_ai, {}).get('ScriptName')
            effective_ai = raw_ai if raw_ai and script else default_ai
            ai = ai_table[effective_ai]
            if (int(ai.get('LiveTime') or 0) or int(ai.get('DisappearOnTimeout') or 0)
                    or not (common / 'script/newai' / ai['ScriptName'] / 'main.lua').is_file()):
                raise ValueError(f'NPC AI has no stationary lifecycle {(midpoint, tpl)}')
            if native_meta is None and str(tpl) not in created:
                item = dict(static)
                item.update({key: meta[key] for key in IDENTITY_FIELDS if key in item and key in meta})
                # The scene can display and select these actors. Dedicated services remain on
                # genuine native handlers, so no unrelated vendor or placeholder UI is inherited.
                item.update(TemplateID=str(tpl), ClientTemplateID=str(tpl), DisplayName=name,
                            AIData=str(default_ai), AIDataID='0', ActorType='4', SpeciesType='2',
                            Pattern='100', Invincible='1', NeverBeHit='1', ImmunePassiveMove='1',
                            CanbeThrown='0', Profit='0', ShopID='0')
                dialog = meta['DefaultDialogText'].split('<#D/>', 1)[0]
                item['DefaultDialogText'] = dialog + '<#D/>' if dialog.startswith('<#D>') else dialog
                created[str(tpl)] = item
            if old:
                point_id = old['id']
                struct.pack_into('<iii', native_raw, old['record_offset'] + 16,
                                 *(round(value * 1024) for value in native_pos))
            else:
                point_id = max(used, default=-1) + 1
                used.add(point_id)
                direction, = struct.unpack_from('<H', packed_raw, authored['record_offset'] + 30)
                adds.append(make_record(tpl, point_id, native_pos, direction, effective_ai))
                points.append(dict(authored, id=point_id,
                                   **dict(zip('xyz', (round(value * 1024) for value in native_pos)))))
            details.append({'scene': midpoint, 'name': name, 'template': tpl, 'clientPoint': authored['id'],
                            'nativePoint': point_id, 'nativeAi': effective_ai, 'script': ai['ScriptName'],
                            'clientCm': source_pos, 'serverCm': native_pos, 'groundCm': floor,
                            'sharedGroundDisplacementCm': displacement, 'versionMask': int(meta['HideInVersion'] or 0),
                            'repositioned': bool(old), 'existingTemplate': native_meta is not None})
        packed_result = append_scn(bytes(native_raw), adds)
        original_blocks, candidate_blocks = (dict(blocks(raw)) for raw in (native_path.read_bytes(), packed_result))
        assert original_blocks.keys() == candidate_blocks.keys()
        assert all(original_blocks[key] == candidate_blocks[key] for key in original_blocks if key != 1)
        candidate = put(native_path, packed_result)
        resulting_points = scn(candidate)
        ids = [p['id'] for p in resulting_points if p['kind'] == 'single']
        assert len(ids) == len(set(ids))
        if midpoint == 147:
            def custom(scene_points):
                return [r for r in scene_points if r['kind'] == 'single' and r['id'] in {185, 209, 229}]
            signature = lambda ps: [{k: v for k, v in r.items() if k != 'record_offset'} for r in ps]
            assert signature(custom(resulting_points)) == signature(custom(scn(native_path)))

    if created:
        original = npc_path.read_bytes()
        candidate = append_records(original, npc_table['headers'], list(created.values()), key='TemplateID')
        assert candidate.startswith(original)
        _, loaded = rows(put(npc_path, candidate))
        assert all(loaded[key] == value for key, value in native.items())
        assert added_templates(loaded, native) == sorted(map(int, created))
    if not nearby_only:
        schedule = common / 'script/activity/spawn_npc.lua'
        put(schedule, close_older_scheduled_duplicates(schedule.read_bytes()))
    report = {'files': files, 'points': details, 'clientAssetSha256': gmi_hash,
              'confirmedClassicOnlyHideMaps': classic_evidence, 'newTemplates': sorted(map(int, created)),
              'scenes': dict(Counter(row['scene'] for row in details)),
              'deployed': False, 'liveVerified': False}
    (out / 'deployment-inputs.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', 'utf-8')
    print(f'{len(details)} service points prepared across {len(selected)} scenes, {len(created)} templates.')


def added_templates(after, before):
    return sorted(int(key) for key in after.keys() - before.keys())


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    for arg in ('common', 'export', 'gmi', 'code', 'out'):
        parser.add_argument('--' + arg, type=Path, required=True)
    parser.add_argument('--nearby-only', action='store_true',
                        help='Stage the three adjacent-cell additions on a tree with the first service batch applied')
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=False)
    stage(args.common, args.export, args.gmi, args.code, args.out, args.nearby_only)
