"""Project the active client's elite_notice identities for the authoritative GS panel."""

from argparse import ArgumentParser
from collections import defaultdict
import csv
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import sys
import unicodedata


PUBLIC_TYPES = {'1', '5', '9'}
NPC_CLASSES = {'6': 'elite', '8': 'Boss'}
EXCLUDED_CLONES = {5284, 5298, 5299, 5302, 5303}


def decode(raw):
    return raw.decode('utf-16') if raw.startswith((b'\xff\xfe', b'\xfe\xff')) else raw.decode('utf-8-sig')


def positive_string(value):
    return int(value) if value and value.isdigit() else 0


def actor_name(value):
    value = unicodedata.normalize('NFKC', value or '').strip()
    return re.sub(r'[0-9]+$', '', re.sub(r'\s+', '', value)).casefold()


def same_actor(left, right):
    if not left or not right:
        return False
    model = (left.get('AvatarTemplate') or '').strip().casefold()
    if not model or model != (right.get('AvatarTemplate') or '').strip().casefold():
        return False
    a, b = [actor_name(actor.get('DisplayName')) for actor in (left, right)]
    return bool(a and a == b or left.get('Index') and left['Index'] == right.get('Index'))


def green_actor(row):
    return (row and row.get('ActorType') in ('5', '6') and
            not positive_string(row.get('HideInExport')) and
            not (positive_string(row.get('HideInVersion')) & 4))


def extend_catalog(source, runtime, client_npc, scene_code, out, *, overlay=None, schedules=()):
    tools = Path(__file__).resolve().parents[1]
    sys.path.insert(0, str(tools / 'WorldServiceFix'))
    from audit_world_services import scn, table

    def id_rows(path, column):
        return {int(row[column]): row for row in table(path) if positive_string(row.get(column))}

    def native_path(relative):
        changed = overlay / relative if overlay is not None else None
        return changed if changed is not None and changed.is_file() else runtime / relative

    native = id_rows(native_path('setting/npc.txt'), 'TemplateID')
    client = id_rows(client_npc, 'TemplateID')
    visible_client = {i: row for i, row in client.items() if green_actor(row)}
    # MirAct54 re-skinned these two exact named encounters and localized the
    # labels without changing their authored NPC index or scene identity.
    reskins = {
        (248, 1540): ('Demonized Pincer Bug 1540', '魔化钳虫1540',
                      'AvatarData Mir2_CaveInsect.AvatarData_CaveInsect_05',
                      'AvatarData Mir2_CaveInsect.AvatarData_CaveInsect_05_3'),
        (248, 1541): ('Demonized White Boar 1541', '魔化白野猪1541',
                      'AvatarData Mir2_OrcPigMan.AvatarData_PigMan_03',
                      'AvatarData Mir2_OrcPigMan.AvatarData_PigMan_05_3'),
    }

    def same_identity(mid, native_id, client_id):
        left, right = native.get(native_id), visible_client.get(client_id)
        if same_actor(left, right):
            return True
        expected = reskins.get((mid, native_id)) if native_id == client_id else None
        return bool(expected and left and right and left['Index'] == right['Index']
                    and left['Quality'] == right['Quality'] == '6' and expected == (
                        left['DisplayName'], right['DisplayName'],
                        left['AvatarTemplate'], right['AvatarTemplate']))

    scenes = id_rows(native_path('setting/scene.txt'), 'SceneID')
    source_raw = source.read_bytes()
    text = decode(source_raw)
    all_rows = list(csv.reader(text.splitlines(), delimiter='\t'))
    catalog = {(int(row[2]), int(row[1])): row for row in all_rows[2:]
               if row[4] in ('Boss', 'elite') and positive_string(row[1])}
    ordered = defaultdict(list)
    for (scene, _), row in catalog.items():
        ordered[scene].append(row)
    origins = defaultdict(set)
    unsupported = []
    excluded = defaultdict(int)
    cpp = scene_code.read_text('utf8')
    cpp = cpp[cpp.index('void CSceneFileMgr::Init_AdditionalProcessNpcs()'):]
    cpp = re.sub(r'//[^\r\n]*|/\*[\s\S]*?\*/', '', cpp)
    blocks = {int(mapid): set(map(int, re.findall(r'\d+', body)))
              for mapid, body in re.findall(r'm_mapBlockNpc\[(\d+)\]\s*=\s*\{([^}]+)\}', cpp)}

    def record(scene, npc, origin):
        meta = native.get(npc, {})
        if meta.get('ActorType') not in ('5', '6') or meta.get('Quality') not in NPC_CLASSES:
            return
        if (npc in EXCLUDED_CLONES or npc in blocks.get(scene, ()) or
                scenes[scene]['Type'] not in PUBLIC_TYPES):
            excluded[scenes[scene]['Type']] += 1
            return
        origins[scene, npc].add(origin)

    for mid, scene in scenes.items():
        key = scene['ConfigName']
        path = native_path(Path('scene') / key / (key + '.scn'))
        if not path.is_file():
            unsupported.append({'scene': mid, 'config': key})
            continue
        try:
            for point in scn(path):
                label = point['kind'] + ('-automatic' if point['auto'] else '-conditional')
                for template in point['templates']:
                    record(mid, template, label)
        except (ValueError, AssertionError, struct.error) as error:
            unsupported.append({'scene': mid, 'config': key, 'reason': str(error)})

        scripts = runtime / 'script/scene' / key
        if scripts.is_dir() and scene['Type'] in PUBLIC_TYPES:
            for script in scripts.glob('*'):
                if script.suffix not in ('.lua', '.uh', '.lh'):
                    continue
                lua = re.sub(r'--\[\[[\s\S]*?\]\]|--[^\r\n]*', '', script.read_text('utf-8-sig', errors='replace'))
                for template in re.findall(r'\bbatSpawnNpc\s*,\s*param\s*=\s*\{\s*(\d+)', lua):
                    record(mid, int(template), f'scene-script:{script.name}')

    sections = re.split(r'INT32\s+nMapID_1\s*=\s*(\d+)\s*;', cpp)
    for raw_mid, section in zip(sections[1::2], sections[2::2]):
        mid = int(raw_mid)
        if mid not in scenes or not re.search(r'm_vecAddSpawnNpcs\.(?:insert|emplace)', section):
            continue
        for variable, template in re.findall(r'\b(Npc_\w+)\.nTemplateID\s*=\s*(\d+)\s*;', section):
            if re.search(rf'\.push_back\({variable}\)', section):
                record(mid, int(template), 'native-extra-spawn')

    # These two names and models were independently checked against the live
    # schedule and client assets. Their old client ID collides with an unrelated
    # native actor, so the aliases must stay bound to the proper scene.
    known_aliases = {(55, 5273): 5201, (66, 5657): 5202}
    for key in {*known_aliases, *schedules}:
        record(*key, 'activity-schedule')

    next_index = 1 + max(int(row[0]) for row in all_rows[2:])
    additions, aliases, bindings, omitted = [], [], [], []
    for (mid, server_id), labels in sorted(origins.items()):
        meta = native[server_id]
        category = NPC_CLASSES[meta['Quality']]
        client_id = positive_string(meta.get('ClientTemplateID')) or server_id
        same_map = {int(r[1]): r for r in ordered[mid] if r[4] == category}
        match = known_aliases.get((mid, server_id))
        if match and not (match in same_map and same_identity(mid, server_id, match)):
            raise ValueError(f'Known boss alias evidence changed for {mid}/{server_id}')
        if not match and client_id in same_map and same_identity(mid, server_id, client_id):
            match = client_id
        if not match and server_id in same_map and same_identity(mid, server_id, server_id):
            match = server_id
        if not match:
            matches = [i for i in same_map if same_identity(mid, server_id, i)]
            if len(matches) == 1:
                match = matches[0]
        if not match and not same_identity(mid, server_id, client_id):
            exact = [i for i, row in visible_client.items() if same_actor(meta, row) and row.get('Quality') == meta['Quality']]
            if len(exact) == 1:
                client_id = exact[0]
        if not match and (mid, client_id) not in catalog and same_identity(mid, server_id, client_id):
            projected = visible_client[client_id]
            name = (projected.get('DisplayName') or '').strip()
            base_name = re.sub(r'\d+$', '', name).strip()
            if base_name:
                name = base_name
            matching = [r for rows in ordered.values() for r in rows
                        if int(r[1]) == client_id and r[4] == category]
            presentation = matching[0] if matching and all(r[7:9] == matching[0][7:9] and r[18] == matching[0][18]
                                                         for r in matching) else None
            icon = presentation[18] if presentation else ''
            badge, badge_index = presentation[7:9] if presentation else ('0', '0')
            version = presentation[19] if presentation and all(r[19] == presentation[19] for r in matching) else '0'
            entry = [str(next_index), str(client_id), str(mid), '', category, name,
                     '1', badge, badge_index, '0', '', '', '', '', '', '', '0', '0', icon, version]
            catalog[mid, client_id] = entry
            ordered[mid].append(entry)
            additions.append(entry)
            next_index += 1
            match = client_id
        info = {'map': mid, 'native': server_id, 'name': meta['DisplayName'], 'model': meta['AvatarTemplate'],
                'kind': category, 'origins': sorted(labels)}
        if match:
            info['client'] = match
            if (mid, server_id) in reskins:
                info['identity_evidence'] = 'Same scene, template, authored index and elite quality; translated name and refreshed client skin'
                info['client_model'] = visible_client[match]['AvatarTemplate']
            bindings.append(info)
            if match != server_id:
                aliases.append((mid, server_id, match))
        else:
            info['clientTemplateID'] = client_id
            info['reason'] = 'Ambiguous or mismatched canonical model, name or category'
            omitted.append(info)

    if len(catalog) > 512:
        raise ValueError(f'The owned 744 envelope cannot safely display {len(catalog)} identities')
    separator = '\r\n' if '\r\n' in text else '\n'
    if all_rows[0][10:16] != [f'Spawn_Time_{i}' for i in range(1, 7)]:
        raise ValueError('Unexpected original spawn-time column layout')
    # The native world map falls back to these columns when an actual row carries
    # zero. Empty them for dynamic enemy rows only, so zero stays unknown.
    original = text.splitlines(keepends=True)
    cleared = 0
    for i, line in enumerate(original[2:], start=2):
        cells = line.rstrip('\r\n').split('\t')
        if cells[4] in ('Boss', 'elite') and positive_string(cells[1]) and any(cells[10:16]):
            cells[10:16] = [''] * 6
            original[i] = '\t'.join(cells) + line[len(line.rstrip('\r\n')):]
            cleared += 1
    output_text = ''.join(original)
    if additions:
        output_text += ('' if text.endswith(('\r', '\n')) else separator)
        output_text += separator.join('\t'.join(row) for row in additions) + separator
    if source_raw.startswith(b'\xff\xfe'):
        candidate = b'\xff\xfe' + output_text.encode('utf-16le')
    elif source_raw.startswith(b'\xfe\xff'):
        candidate = b'\xfe\xff' + output_text.encode('utf-16be')
    else:
        candidate = (b'\xef\xbb\xbf' if source_raw.startswith(b'\xef\xbb\xbf') else b'') + output_text.encode('utf8')
    alias_keys = {(scene, server_id) for scene, server_id, _ in aliases}
    blocked = sorted((mid, npc) for mid, npc in catalog.keys() - alias_keys
                     if not same_identity(mid, npc, npc))
    transforms = aliases + [(mid, npc, 0) for mid, npc in blocked]
    out.mkdir(parents=True, exist_ok=True)
    enriched = out / 'elite_notice.txt'
    enriched.write_bytes(candidate)
    (out / 'coverage-report.json').write_text(json.dumps({
        'catalog_original_sha256': sha256(source_raw).hexdigest().upper(),
        'catalog_candidate_sha256': sha256(candidate).hexdigest().upper(),
        'public_roster': bindings, 'omitted': omitted, 'unavailable_maps': unsupported,
        'excluded_spawn_points_by_scene_type': excluded, 'catalog_additions': additions,
        'verified_aliases': aliases, 'blocked_mismatched_direct_keys': blocked,
        'removed_static_presentation_schedules': cleared, 'maximum_wire_rows': len(catalog),
        'maximum_744_body_bytes': 4 + len(catalog) * 12,
    }, ensure_ascii=False, indent=2) + '\n', 'utf8')
    print(f'{len(bindings)} public SCN/script bindings, {len(aliases)} model/name aliases, '
          f'{len(additions)} new display rows, {len(omitted)} unresolved, {len(catalog)} maximum wire rows')
    return enriched, transforms


def generate(source, output, aliases=()):
    raw = source.read_bytes()
    text = raw.decode('utf-16') if raw.startswith((b'\xff\xfe', b'\xfe\xff')) or b'\x00' in raw[:100] else raw.decode('utf-8-sig')
    rows = csv.reader(text.splitlines(), delimiter='\t')
    fields = next(rows)
    if fields[:7] != ['Index', 'NPC_ID', 'Scene_ID', '', 'NPC_Type', 'NPC_Name', 'Trace']:
        raise ValueError('Unexpected elite_notice layout')
    next(rows)  # Client-only export column flags.
    keys = set()
    bosses = set()
    for row in rows:
        if len(row) != len(fields):
            raise ValueError(f'Wrong column count at elite_notice row {rows.line_num}')
        if row[4] not in ('Boss', 'elite') or row[1] == '0':
            continue
        npc, scene = int(row[1]), int(row[2])
        if (scene, npc) in keys or not 0 < npc < 65536 or not 0 < scene < 65536:
            raise ValueError(f'Duplicate or unrepresentable elite_notice identity {npc}/{scene}')
        keys.add((scene, npc))
        if row[4] == 'Boss':
            bosses.add((scene, npc))
    lines = ['#pragma once', '', '#include <array>', '#include <cstdint>', '', 'namespace cqyh::elite_panel::catalog {',
             f'// elite_notice.txt SHA-256 {sha256(raw).hexdigest().upper()}',
             '// Only identity keys, never the original client schedule or portal placeholders.',
             'inline constexpr std::uint32_t keys[] = {']
    for scene, npc in sorted(keys):
        lines.append(f'    ({scene}u << 16) | {npc}u,')
    lines.extend(['};', '', '// Native WorldMap types: elite=0; Boss=1/2; portal=3/4.',
                  '// Type describes the actor category, never its live/future state.',
                  'inline constexpr std::uint32_t bosses[] = {'])
    for scene, npc in sorted(bosses):
        lines.append(f'    ({scene}u << 16) | {npc}u,')
    lines.extend(['};', '', 'struct Alias { std::uint32_t nativeKey; std::uint16_t clientTemplate; };',
                  f'inline constexpr std::array<Alias, {len(aliases)}> aliases{{{{'])
    for scene, native, client in sorted(aliases):
        lines.append(f'    {{({scene}u << 16) | {native}u, {client}u}},')
    lines.extend(['}};', '}', ''])
    output.write_text('\n'.join(lines), 'ascii')
    print(f'{len(keys)} elite/boss identities')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    for option in ('commonconfig', 'client_npc', 'scene_code', 'candidate'):
        parser.add_argument('--' + option.replace('_', '-'), type=Path)
    args = parser.parse_args()
    supplied = (args.commonconfig, args.client_npc, args.scene_code, args.candidate)
    if any(supplied):
        if not all(supplied):
            parser.error('Coverage generation requires all four data inputs')
        source, aliases = extend_catalog(args.source, *supplied)
        generate(source, args.output, aliases)
    else:
        generate(args.source, args.output)
