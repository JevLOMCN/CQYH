"""Build scoped NPC dialogs from the current Green sidecar and string tables."""

import argparse
import csv
import json
import math
from pathlib import Path

from stage_map_sidecar_npcs import SpawnTerrain, parse_sidecar, position, to_native


MAPS = {
    93: 'MirDg19', 102: 'MirPb05', 104: 'MirPb06', 105: 'MirDg28', 108: 'MirDg29', 109: 'MirDg28_4',
    113: 'MirDg26', 114: 'MirDg26_1', 115: 'MirDg26_2', 116: 'MirDg27_1', 117: 'MirDg27_2',
    118: 'MirDg27_3', 119: 'MirDg27_4', 123: 'MirDg24_1', 125: 'MirDg27_5', 126: 'MirDg27_6', 134: 'MirDg28_5',
    135: 'MirDg30', 136: 'MirDg30_1', 137: 'MirDg30_2', 138: 'MirDg30_3', 139: 'MirDg30_4', 230: 'MirDg30_5',
}
CHAPTER = {*range(113, 120), 125, 126, *range(135, 140), 230}

# (scene, NPC): (normal StringMap ID, locked StringMap ID, quest requirement)
MENUS = {
    (93, 6482): (645108, 0, 0),
    (93, 6591): (645101, 645102, 451),
    (93, 6931): (711134, 0, 0),
    (102, 6596): (711001, 711002, 0),
    (102, 6609): (480262, 480261, 492),
    (102, 8230): (668071, 0, 0),
    (104, 6620): (711063, 0, 0),
    (104, 6627): (711094, 0, 0),
    (105, 6592): (711003, 0, 0),
    (105, 6619): (711062, 711061, 0),
    (108, 6618): (711067, 0, 0),
    (109, 6625): (711096, 0, 0),
    (109, 6626): (711095, 0, 0),
    (113, 6481): (645107, 0, 0),
    (115, 6548): (645114, 645113, 0),
    (125, 7174): (700690, 0, 0),
    (125, 7176): (700690, 700691, 0),
    (126, 6540): (480264, 0, 0),
    (136, 6938): (711137, 0, 0),
    (137, 6938): (711136, 711135, 543),
    (230, 6947): (711193, 711192, 552),
}

# Verified client navipoint or NPC. Gates use player-level admission of the destination.
# Paid routes are only included when the fee appears in the original text.
# (source scene, NPC, option): (target scene, anchor, minimum level, gold)
ROUTES = {
    (93, 6591, 1): (113, 'TARGET:TeleportTarget_1', 47, 0),
    (93, 6931, 1): (135, 'NPC:6932', 52, 0),
    (102, 6596, 1): (105, 'NPC:6592', 41, 0),
    (102, 6609, 1): (113, '霜峰镇', 47, 30000),
    (102, 8230, 1): (123, 'TARGET:TeleportTarget_5', 30, 0),
    (104, 6620, 1): (108, 'NPC:6618', 50, 0),
    (104, 6627, 1): (109, 'NPC:6626', 51, 0),
    (105, 6592, 1): (102, 'NPC:6596', 0, 0),
    (105, 6619, 1): (104, 'NPC:6620', 50, 0),
    (108, 6618, 1): (105, 'NPC:6619', 41, 0),
    (109, 6625, 1): (134, 'NPC:6628', 52, 0),
    (109, 6626, 1): (104, 'NPC:6627', 50, 0),
    (115, 6548, 1): (116, 'TARGET:TeleportTarget_0', 47, 0),
    (125, 7176, 1): (126, 'TARGET:TeleportTarget_0', 48, 0),
    (126, 6540, 1): (125, '黑岩营地', 47, 0),
    (136, 6938, 1): (137, 'NPC:6938', 52, 0),
    (137, 6938, 1): (136, '觐见台', 52, 0),
    (230, 6947, 1): (230, '主祭台', 52, 0),
}


def table(path, key):
    with path.open(encoding='utf-16', newline='') as stream:
        return {r[key]: r for r in csv.DictReader(stream, delimiter='\t', quoting=csv.QUOTE_NONE)}


def anchor(root, scene, name):
    export = MAPS[scene]
    sidecars = root / 'MapsGlobalInfo'
    extension = '.npc' if name.startswith('NPC:') else '.teleport' if name.startswith('TARGET:') else '.navipoints'
    candidates = parse_sidecar(sidecars / (export + extension))
    if name.startswith('NPC:'):
        locations = [position(p.get('Position')) for p in candidates.iter('NPC') if p.get('TemplateID') == name[4:]]
    elif name.startswith('TARGET:'):
        locations = [position(p.get('Position')) for p in candidates.iter('TeleportTarget') if p.get('Name') == name[7:]]
    else:
        locations = [position(p.get('Position')) for p in candidates.iter('NaviPoint') if p.get('DisplayName') == name]
    if len(locations) != 1:
        raise ValueError((scene, name, len(locations)))
    return locations[0]


def checked_landing(root, native, scene, name):
    export = MAPS[scene]
    source = anchor(root, scene, name)
    x, y, z = to_native(*source)
    client_terrain = SpawnTerrain(root / 'scene' / export / (export + '.phx'))
    server_terrain = SpawnTerrain(native / export / (export + '.phx'))
    teleports = parse_sidecar(root / 'MapsGlobalInfo' / (export + '.teleport'))
    triggers = [(to_native(*position(p.get('Position'))), float(p.get('Radius')))
                for p in teleports.iter('TeleportOrig')]
    gx, gy = math.floor(x / 128), math.floor(y / 128)
    search = [(a, b) for a in range(-8, 9) for b in range(-8, 9)]
    search.sort(key=lambda offsets: (offsets[0] ** 2 + offsets[1] ** 2, offsets))
    for dx, dy in search:
        if name.startswith('NPC:') and dx == dy == 0:
            continue  # Do not land on top of the interactable entity.
        cx, cy = (gx + dx) * 128 + 64, (gy + dy) * 128 + 64
        try:
            client_floor = client_terrain.floor(cx, cy, z + 64)
            server_floor = server_terrain.floor(cx, cy, z + 64)
        except ValueError:
            continue
        if client_floor != server_floor or abs(client_floor - z) > 256:
            continue
        if any(abs(client_floor + 16 - origin[2]) < 768 and
               math.hypot(cx - origin[0], cy - origin[1]) <= radius + 64 for origin, radius in triggers):
            continue
        return cx, cy, client_floor + 16
    raise ValueError((scene, name, source, 'no shared walkable landing'))


def literal(text):
    if ')DIALOG"' in text or '\n' in text or '\r' in text:
        raise ValueError(text)
    return f'u8R"DIALOG({text})DIALOG"'


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--config', type=Path, required=True)
    parser.add_argument('--world', type=Path, required=True)
    parser.add_argument('--native-scene', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    npc = table(args.config / 'npc_green.txt', 'TemplateID')
    strings = table(args.config / 'StringMap_green.txt', 'Key')
    args.output.mkdir(parents=True, exist_ok=True)
    dialogs = {}
    for scene, export in MAPS.items():
        sidecar = parse_sidecar(args.world / 'MapsGlobalInfo' / (export + '.npc'))
        for entry in sidecar.iter('NPC'):
            template = int(entry.get('TemplateID'))
            row = npc.get(str(template))
            if entry.get('NpcType') != '4' or not row or int(row['HideInExport'] or '0') & 4:
                continue
            key = scene, template
            if scene in CHAPTER or key in MENUS:
                dialogs[key] = entry.get('DisplayName'), row['DefaultDialogText']
    missing = set(MENUS) - dialogs.keys()
    if missing:
        raise ValueError(f'Interactive NPC absent from client sidecars: {sorted(missing)}')

    rendered = []
    evidence = []
    for (scene, template), (name, default) in sorted(dialogs.items()):
        normal, locked, quest = MENUS.get((scene, template), (0, 0, 0))
        if not normal and not default:
            continue  # Preserve native UI-only or otherwise unsupported NPC modes.
        primary = strings[str(normal)]['CHN'] if normal else default
        fallback = strings[str(locked)]['CHN'] if locked else ''
        if normal == 711136:
            # The original fee is a runtime placeholder; this server has no
            # authoritative fee rule. Keep the notice and action without a fee.
            primary = primary.replace('，每次传送消耗`~金币', '')
        rendered.append(f'    {{{scene}, {template}, {quest}, {literal(primary)}, {literal(fallback)}}},')
        evidence.append({'scene': scene, 'npc': template, 'name': name, 'normal': normal, 'locked': locked,
                         'quest': quest, 'text': primary})

    routes = []
    lands = []
    for (scene, template, option), (target, name, level, gold) in sorted(ROUTES.items()):
        x, y, z = checked_landing(args.world, args.native_scene, target, name)
        routes.append(f'    {{{scene}, {template}, {option}, {target}, {level}, {gold}, {x}, {y}, {z}}},')
        lands.append({'source': scene, 'npc': template, 'option': option, 'target': target, 'anchor': name,
                      'level': level, 'gold': gold, 'native_cm': [x, y, z]})

    header = '// Generated from Green NPC sidecars and StringMap_green.txt.\n#pragma once\n\n'
    header += 'inline constexpr Dialog Dialogs[] = {\n' + '\n'.join(rendered) + '\n};\n\n'
    header += 'inline constexpr Route Routes[] = {\n' + '\n'.join(routes) + '\n};\n'
    (args.output / 'ws_chapter_npc_data.generated.h').write_text(header, encoding='utf-8', newline='\n')
    (args.output / 'chapter-dialog-evidence.json').write_text(json.dumps({'dialogs': evidence, 'routes': lands},
        ensure_ascii=False, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
