"""Match current client NPC sidecars to shipped SCN points and stage a native overlay."""

import argparse
from collections import Counter, defaultdict
import json
import math
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET

from stage_world_npcs import Terrain, append_records, append_scn, rows, scn, sha, table


CELL = 128
NEAR = 192
MAX_POINT = 1024
DIAGONAL = math.sqrt(0.5)
POSITION = re.compile(r'X=(-?\d+(?:\.\d+)?) Y=(-?\d+(?:\.\d+)?) Z=(-?\d+(?:\.\d+)?)')
SIDECARS = ('npc', 'volume', 'navipoints', 'teleport')

# Prior explicit region customizations. Point185 (Pengzai) is already disabled
# in the native file; it is preserved by the no-inactive-edits rule.
PRESERVE_ABSENCE = {(147, 7119): 'user removed this duplicate transport'}
PRESERVE_POSITION = {(147, 6493): 'user set the stationary scholar to 391,581'}

# Game-owned objects whose state is scripted. Having a client position is not a
# reason to publish a functional-looking NPC outside that state machine.
EVENT_OBJECTS = {6099, 6266, 6535, 6923}
NATIVE_SPAWN_BLOCK = {143: {6160, 6168, 6171}, 147: {6160, 6168, 6171}}


def parse_sidecar(path):
    text = path.read_text('utf-8-sig')
    # The shipping exporter omits IsShow quotes and writes difficulty names such
    # as <噩梦> verbatim inside attributes. Repair those lexical forms in memory.
    text = re.sub(r'(\sIsShow\s*=)(\d+)(?=\s|/>)', r'\1"\2"', text)
    text = re.sub(r'"[^"\r\n]*"', lambda match: match[0].replace('<', '&lt;'), text)
    root = ET.fromstring(text)
    if root.tag != 'root':
        raise ValueError(f'Unexpected sidecar root in {path}')
    return root


def position(text):
    match = POSITION.fullmatch(text)
    if match is None:
        raise ValueError(f'Invalid coordinate {text!r}')
    return tuple(float(value) for value in match.groups())


def map_name(name):
    return re.sub(r'^mir_', 'mir', name.casefold())


def to_native(ox, oy, z):
    return 131072 + (ox - oy) * DIAGONAL, (ox + oy) * DIAGONAL, z


def to_client(x, y, z):
    return (x - 131072 + y) * DIAGONAL, (y - x + 131072) * DIAGONAL, z


def point_cm(point):
    return tuple(point[axis] / 1024 for axis in 'xyz')


class SpawnTerrain(Terrain):
    def floor(self, x, y, query_z):
        """Match GetLowerGrid and the NPC spawn check, including upper floors."""
        if min(x, y, query_z) < 0 or self.raw[:4] != b'xyhp':
            raise ValueError('invalid native terrain or negative spawn point')
        gx, gy = math.floor(x / CELL), math.floor(y / CELL)
        zone = self.zones.get((gx // 4, gy // 4))
        if zone is None:
            raise ValueError('no native PHX zone')
        start, count = zone
        grid = struct.unpack_from('<H', self.raw, start + 4 + 2 * ((gx % 4) * 4 + gy % 4))[0]
        if not 0 < grid <= count:
            raise ValueError('no native PHX ground-grid identity')
        visited = {grid}
        first, _, _, last = struct.unpack_from('<4I', self.raw, start + 97 + 16 * grid)
        while following := first & 127:
            if following > count or following in visited:
                raise ValueError('invalid native PHX layer chain')
            next_first, _, _, next_last = struct.unpack_from('<4I', self.raw, start + 97 + 16 * following)
            if int(query_z / 16) <= next_last & 4095:
                break
            visited.add(following)
            first, last = next_first, next_last
        if last & (1 << 28):
            raise ValueError('native PHX grid outside walkable polygon')
        return ((last >> 12) & 4095) * 16


def planar(a, b):
    return math.dist(a[:2], b[:2])


def nearest(point, nodes):
    return min(nodes, key=lambda item: planar(point, item['position']), default=None)


def visible_name(value):
    return re.sub(r'\d+$', '', value).strip()


def volumes_at(point, volumes):
    return {name for name, low, high in volumes if all(a <= b <= c for a, b, c in zip(low, point, high))}


def layer_records(elements, tag, radius=False):
    return [dict(name=e.attrib.get('Name') or e.attrib.get('DisplayName', ''),
                 display=e.attrib.get('DisplayName', ''), position=position(e.attrib['Position']),
                 **({'radius': float(e.attrib['Radius']), 'server_id': int(e.attrib['ServerID'])} if radius else {}))
            for e in elements if e.tag == tag]


def closest_pairs(left, right):
    distances = sorted((planar(a, point_cm(b)), i, j)
                       for i, a in enumerate(left) for j, b in enumerate(right))
    used_left, used_right, pairs = set(), set(), {}
    for distance, i, j in distances:
        if i not in used_left and j not in used_right:
            used_left.add(i)
            used_right.add(j)
            pairs[i] = distance, right[j]
    return pairs


def overlay_rules(path):
    source = path.read_text('utf-8', errors='replace').split('void CSceneFileMgr::Init_AdditionalProcessNpcs()', 1)[1]
    source = re.sub(r'//[^\r\n]*', '', source)
    result = defaultdict(set)
    parts = re.split(r'INT32\s+nMapID_1\s*=\s*(\d+)\s*;', source)
    for scene, body in zip(parts[1::2], parts[2::2]):
        result[int(scene)].update(map(int, re.findall(r'\bNpc_\w+\.nID\s*=\s*(\d+)\s*;', body)))
    blocks = {int(mid): set(map(int, re.findall(r'\d+', values)))
              for mid, values in re.findall(r'm_mapBlockNpc\[(\d+)\]\s*=\s*\{([^}]+)\}', source)}
    if not result or not blocks:
        raise ValueError('Native add/block rules did not parse')
    return result, blocks


def stage(export, common, scene_code, out):
    assets = export / 'native-world' / 'MapsGlobalInfo'
    archives = export / 'native-world' / 'scene'
    maps, map_aliases = defaultdict(list), defaultdict(list)
    settings = table(common / 'setting/scene.txt')
    for row in settings['rows']:
        entry = dict(zip(settings['headers'], row))
        if entry.get('SceneID', '').isdigit():
            maps[entry['ConfigName'].casefold()].append(entry)
            map_aliases[map_name(entry['ConfigName'])].append(entry)
    archival, archive_aliases = defaultdict(list), defaultdict(list)
    for path in archives.glob('*/*.scn'):
        archival[path.stem.casefold()].append(path)
        archive_aliases[map_name(path.stem)].append(path)
    sidecars = defaultdict(dict)
    sidecar_name = re.compile(rf'(.+)\.({"|".join(SIDECARS)})(?:\.xml)?$', re.IGNORECASE)
    for path in assets.iterdir():
        match = sidecar_name.fullmatch(path.name)
        if match:
            key, suffix = map(str.casefold, match.groups())
            if suffix in sidecars[key]:
                raise ValueError(f'Ambiguous sidecar {path}')
            sidecars[key][suffix] = path
    npc_table, nps = rows(common / 'setting/npc.txt')
    _, cps = rows(export / 'config/npc.txt', True)
    ai_table = table(common / 'setting/new_ai.txt')
    ais = {int(r['AIID']): r for row in ai_table['rows']
           if (r := dict(zip(ai_table['headers'], row)))['AIID'].isdigit()}
    scene_overlays, protected = overlay_rules(scene_code)
    common_ai = next((k for k, v in ais.items()
                      if v.get('AIDescription') == 'Swven authored ordinary NPC stationary'), None)
    if common_ai is None:
        raise ValueError('Missing the existing verified stationary service-NPC AI')
    donor = nps['6155']
    if donor['Pattern'] != '100':
        raise ValueError('Stationary template 6155 has changed')
    template_fields = {'Index', 'BodyType', 'NameID', 'DisplayName', 'Level', 'GroupID', 'Quality',
                       'ClientTemplateID', 'DefaultDialogText', 'IdentityName', 'IdentityIcon', 'NPCIcon',
                       'HUDDisplayIcon', 'ActorName', 'AvatarTemplate', 'FaceToActorWhenInteract', 'HideHUDName'}
    source_inputs = {path: sha(path.read_bytes()) for path in (
        scene_code, common / 'setting/scene.txt', common / 'setting/npc.txt', common / 'setting/new_ai.txt',
        export / 'config/npc.txt', export / 'resource-inventory.json')}
    report, map_audit, created, files = [], [], {}, []

    def put(rel, raw):
        original = common / rel
        target = out / 'commonconfig' / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(raw)
        files.append({'relative': rel.as_posix(), 'before': sha(original.read_bytes()), 'after': sha(raw)})

    def scripted_ai(native, point=None):
        ai = int((point or {}).get('ai', 0)) or int(native.get('AIData') or 0)
        row = ais.get(ai)
        script = (row or {}).get('ScriptName') or ais[0]['ScriptName']
        main = common / 'script' / 'newai' / script / 'main.lua'
        if ai <= 0 or row is None or not main.is_file():
            return None
        if int(row.get('LiveTime') or 0) or row.get('DisappearOnTimeout') == '1':
            return None
        uh = main.with_suffix('.uh')
        if uh.is_file() and re.search(r'\bbatSuicide\b', uh.read_text('utf-8-sig', errors='replace')):
            return None
        return ai

    for key, sidecar in sorted(sidecars.items()):
        layers = {suffix: parse_sidecar(p) for suffix, p in sidecar.items()}
        config_name = sidecar_name.fullmatch(next(iter(sidecar.values())).name)[1]
        devices = [node.attrib for node in layers.get('npc', ()) if node.tag == 'NPC']
        by_template = defaultdict(list)
        for node in devices:
            if int(node['NpcType']) == 4:
                by_template[int(node['TemplateID'])].append(node)
        options = maps[key]
        if not options:
            options = [m for m in map_aliases[map_name(key)] if m['ConfigName'].casefold() not in sidecars]
        scene = options[0] if len(options) == 1 else None
        mid = int(scene['SceneID']) if scene else None
        volume = [(v.attrib['Name'], position(v.attrib['MinPos']), position(v.attrib['MaxPos']))
                  for v in layers.get('volume', ()) if v.tag == 'VolumeMapSize']
        nav = layer_records(layers.get('navipoints', ()), 'NaviPoint')
        portals = layer_records(layers.get('teleport', ()), 'TeleportOrig', True)
        arrivals = layer_records(layers.get('teleport', ()), 'TeleportTarget')
        map_audit.append({'map': config_name, 'scene': mid,
                          'sidecars': {suffix: {'sha256': sha(path.read_bytes()), 'entries': len(layers[suffix])}
                                       for suffix, path in sidecar.items()},
                          'actor_types': Counter(node['NpcType'] for node in devices)})
        if not by_template:
            continue
        file = common / 'scene' / scene['ConfigName'] / (scene['ConfigName'] + '.scn') if scene else None
        archive_options = archival[key] or [p for p in archive_aliases[map_name(key)] if p.stem.casefold() not in sidecars]
        packed = archive_options[0] if len(archive_options) == 1 else None
        raw, points, source_points = None, [], []
        if file and file.is_file():
            raw = file.read_bytes()
            points = scn(file)
            source_inputs[file] = sha(raw)
        packed_raw = packed.read_bytes() if packed else None
        if packed and packed_raw[4:8] == struct.pack('<I', 12):
            source_points = scn(packed)
            source_inputs[packed] = sha(packed_raw)
        existing_count = sum(p['kind'] == 'single' for p in points)
        used = {p['id'] for p in points if p['kind'] == 'single'} | scene_overlays[mid]
        packed_ids = {p['id'] for p in source_points if p['kind'] == 'single'}
        native_index, source_index = defaultdict(list), defaultdict(list)
        for p in points:
            for tpl in p['templates']:
                native_index[tpl].append(p)
        for p in source_points:
            if p['kind'] == 'single':
                source_index[p['templates'][0]].append(p)
        edited, additions, terrain, packed_terrain = {}, [], None, None
        for tpl, locations in sorted(by_template.items(), key=lambda item: (not native_index[item[0]], item[0])):
            client_row, native_row = cps.get(str(tpl), {}), nps.get(str(tpl), {})
            locs = [position(node['Position']) for node in locations]
            target_points = [to_native(*loc) for loc in locs]
            pairs = closest_pairs(target_points, source_index[tpl])
            current = native_index[tpl]
            pairs_existing = closest_pairs(target_points, current)
            explicitly_positioned = PRESERVE_POSITION.get((mid, tpl))
            seen = set()
            for i, node in enumerate(locations):
                loc = locs[i]
                r = dict(point=node['Name'], config=config_name, scene=mid,
                         template=tpl, display=node['DisplayName'], position=loc, function=int(node['NpcFuncType']),
                         volumes=sorted(volumes_at(loc, volume)))
                report.append(r)
                for label, entries in (('nav', nav), ('portal', portals), ('arrival', arrivals)):
                    close = nearest(loc, entries)
                    if close:
                        r[label] = {'name': close['name'], 'distance_cm': round(planar(loc, close['position']))}
                evidence = pairs.get(i)
                is_duplicate = loc in seen
                seen.add(loc)
                if scene is None:
                    r['status'] = 'no-unique-native-scene'
                    continue
                if raw is None:
                    r['status'] = 'native-scn-missing'
                    continue
                if is_duplicate:
                    r['status'] = 'duplicate-xml-position'
                    continue
                if ((mid, tpl) in PRESERVE_ABSENCE or tpl in protected.get(mid, ()) or
                        tpl in NATIVE_SPAWN_BLOCK.get(mid, ())):
                    r['status'] = 'server-suppressed'
                    continue
                existing = pairs_existing.get(i)
                if existing:
                    distance, old = existing
                    r.update(native_id=old['id'], native_auto=old['auto'], native_distance_cm=round(distance))
                if explicitly_positioned and existing:
                    r.update(status='user-position-preserved', reason=explicitly_positioned)
                    continue
                if not evidence or evidence[0] > NEAR:
                    if existing and existing[0] <= NEAR:
                        r['status'] = 'native-present-without-packed-match'
                    else:
                        r['status'] = 'no-unique-packed-point'
                    continue
                _, ref = evidence
                r.update(packed_id=ref['id'], packed_auto=ref['auto'], packed_distance_cm=round(evidence[0]))
                if existing and existing[0] <= NEAR:
                    r['status'] = ('native-active' if old['auto'] else 'native-conditional') if old['auto'] == ref['auto'] else 'native-auto-policy-preserved'
                    continue
                if not ref['auto'] or tpl in EVENT_OBJECTS:
                    r['status'] = 'client-conditional-or-event'
                    continue
                if (client_row.get('ActorType') != '4' or client_row.get('HideInExport', '0') not in ('', '0') or
                        client_row.get('HideInVersion', '0') not in ('', '0')):
                    r['status'] = 'client-template-unavailable-or-version-filtered'
                    continue
                body = client_row['BodyType']
                if body == 'body0x0' and not native_row:
                    r['status'] = 'non-interactive-scene-object'
                    continue
                if current and (not existing or not old['auto'] or old['kind'] != 'single' or
                                len(current) != len(locations)):
                    r['status'] = 'existing-actor-layout-or-state-preserved'
                    continue
                ai = scripted_ai(native_row, old if existing else None) if native_row else common_ai
                if not ai:
                    r['status'] = 'native-ai-missing-or-temporary'
                    continue
                x, y, z = point_cm(ref)
                if existing and volumes_at(to_client(*point_cm(old)), volume) != volumes_at(loc, volume):
                    r['status'] = 'position-crosses-authored-room'
                    continue
                hazard = nearest(loc, portals)
                if body != 'body0x0' and hazard and planar(loc, hazard['position']) <= hazard['radius'] + 64:
                    r['status'] = 'position-overlaps-teleport-trigger'
                    continue
                busy = [p for p in points if p['auto'] and p['kind'] == 'single' and p['templates'][0] != tpl and
                        int(p['x'] / 1024) // CELL == int(x) // CELL and int(p['y'] / 1024) // CELL == int(y) // CELL and
                        abs(p['z'] / 1024 - z) < CELL]
                if busy:
                    r['occupants'] = [p['templates'][0] for p in busy]
                    same_name = any(visible_name(node['DisplayName']) == visible_name(
                        cps.get(str(p['templates'][0]), nps.get(str(p['templates'][0]), {})).get('DisplayName', '')) for p in busy)
                    if same_name or body != 'body0x0':
                        r['status'] = 'position-occupied-by-native-actor'
                        continue
                try:
                    if terrain is None:
                        phx = file.with_suffix('.phx')
                        terrain = SpawnTerrain(phx)
                        source_inputs[phx] = terrain.sha256
                    ground = terrain.floor(x, y, z + CELL)
                    r['native_floor_cm'] = ground
                    if abs(z - ground) > CELL * 2:
                        # Both versions can encode an arbitrary request Z for an
                        # exact XY. AddNpc uses the resolved PHX height.
                        if packed_terrain is None:
                            donor_phx = packed.with_suffix('.phx')
                            packed_terrain = SpawnTerrain(donor_phx)
                            source_inputs[donor_phx] = packed_terrain.sha256
                        if packed_terrain.floor(x, y, z + CELL) != ground:
                            raise ValueError('client and native collision resolve different floors')
                        r['height_resolved_by_both_phx'] = True
                except (ValueError, OSError, struct.error) as exc:
                    r.update(status='native-terrain-rejected', reason=str(exc))
                    continue
                if existing:
                    # The old point ID, script payload, state, range and AI are used by native scene logic.
                    edited[old['record_offset']] = (ref['x'], ref['y'], ref['z'])
                    old.update({axis: ref[axis] for axis in 'xyz'})
                    r.update(status='repositioned', target_native_cm=point_cm(ref), native_ai=ai)
                    continue
                # Do not use any point ID referenced by the shipped SCN or native overlay.
                limit = max(used | packed_ids, default=-1) + 1
                if limit >= MAX_POINT or existing_count + len(additions) + 1 >= MAX_POINT:
                    r['status'] = 'native-point-capacity'
                    continue
                used.add(limit)
                if not native_row:
                    item = dict(donor)
                    item.update({k: client_row[k] for k in template_fields & item.keys() & client_row.keys()})
                    item.update(TemplateID=str(tpl), ClientTemplateID=str(tpl), AIData=str(ai), AIDataID='0',
                                ActorType='4', SpeciesType='2', Pattern='100', Invincible='1', NeverBeHit='1',
                                ImmunePassiveMove='1', CanbeThrown='0', Profit='0')
                    created[str(tpl)] = item
                record = bytearray(148)
                struct.pack_into('<ii', record, 0, tpl, limit)
                struct.pack_into('<iii', record, 16, ref['x'], ref['y'], ref['z'])
                direction = struct.unpack_from('<H', packed_raw, ref['record_offset'] + 30)[0]
                if direction >= 8192:
                    raise ValueError(f'Out-of-range packed facing for {tpl}: {direction}')
                struct.pack_into('<H', record, 30, direction)
                struct.pack_into('<i', record, 44, ai)
                struct.pack_into('<iiii', record, 60, 1, 1, 10000, 10000)
                additions.append(bytes(record))
                points.append(dict(ref, id=limit))
                r.update(status='added', native_id=limit, native_ai=ai, target_native_cm=point_cm(ref),
                         rotates=direction, uses_existing_business=bool(native_row))

        if edited or additions:
            candidate = bytearray(raw)
            for offset, xyz in edited.items():
                struct.pack_into('<iii', candidate, offset + 16, *xyz)
            result = append_scn(bytes(candidate), additions) if additions else bytes(candidate)
            put(file.relative_to(common), result)
            check = scn(out / 'commonconfig' / file.relative_to(common))
            ids = [p['id'] for p in check if p['kind'] == 'single']
            assert len(ids) == len(set(ids)) and all(0 <= i < MAX_POINT for i in ids)

    if created:
        rel = Path('setting/npc.txt')
        data = (common / rel).read_bytes()
        updated = append_records(data, npc_table['headers'], list(created.values()), key='TemplateID')
        assert updated.startswith(data)
        put(rel, updated)
        new_table = table(out / 'commonconfig' / rel)
        assert len(new_table['rows']) == len(npc_table['rows']) + len(created)
        assert new_table['badRows'] == npc_table['badRows']

    manifest = dict(summary=Counter(r['status'] for r in report), maps=map_audit, entries=report, files=files,
                    tables_added=sorted(map(int, created)), source_inputs={str(k): v for k, v in source_inputs.items()},
                    live_spawn_verified=False, gui_verified=False)
    (out / 'MANIFEST.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), 'utf-8')
    print(json.dumps({'summary': manifest['summary'], 'files': len(files), 'maps': len(map_audit)}))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--export', type=Path, required=True)
    parser.add_argument('--commonconfig', type=Path, required=True)
    parser.add_argument('--scene-code', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    stage(args.export, args.commonconfig, args.scene_code, args.output)
