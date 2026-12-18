"""Stage source-matched Demon Dragon variants and the map 244 boss positions."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

from audit_settings import sha
from stage_green_harvest import GROUP_END, numeric_key, read, read_scene, write_table
from stage_portals import Terrain

TOOLS = Path(__file__).resolve().parents[1]
sys.path.extend((str(TOOLS / 'WorldServiceFix'), str(TOOLS / 'TalentAudit'),
                 str(TOOLS / 'SwvenClientSync/NewFeatures/WorldNpcs')))
from audit_world_services import scn
from stage_world_npcs import append_scn

FAMILIES = {
    3320: (1135, 3781), 3321: (1131, 3780), 3322: (1139, 3785),
    3323: (1133, 3782), 3324: (1132, 3780), 3325: (1139, 3785),
    3326: (1137, 3784), 3327: (1137, 3784), 3328: (1131, 3780),
    3329: (1133, 3782), 3330: (1138, 3787), 3331: (1133, 3782),
}
COMMON_DROP = '魔龙城小怪通用爆率'
SINGLE_SPAWN_LIMIT = 1024
SINGLE_SPAWN_SIZE = 148


def csharp_json(path):
    return json.loads(re.sub(r',\s*([\]}])', r'\1', path.read_text(encoding='utf-8-sig')))


def map_rows(path):
    return {int(row['SceneID']): row for row in read(path)[1] if row['SceneID'].isdigit()}


def points_for(raw, terrain):
    source_cells = sorted({tuple(map(int, point.split(','))) for point in raw})
    native = {}
    for cell in source_cells:
        x, y = ((axis - 1) * 128 + 64 for axis in cell)
        # Select the surface returned by the native PHX height chain.
        p = terrain.sample((x * 1024, y * 1024, 65536 * 1024))
        assert p.get('present') and not p['blocked'], cell
        native[cell] = (x * 1024, y * 1024, p['groundHeight'] * 1024)
    return native


def evenly_spaced(source, count, blocked=frozenset(), seed=0):
    available = [cell for cell in source if (cell[0] - 1, cell[1] - 1) not in blocked]
    assert 0 < count <= len(available)
    # Start near the center, then choose the point furthest from existing picks.
    cx = sum(x for x, _ in available) / len(available)
    cy = sum(y for _, y in available) / len(available)
    first = min(available, key=lambda cell: ((cell[0] - cx)**2 + (cell[1] - cy)**2, cell))
    selected = [first]
    available.remove(first)
    while len(selected) < count:
        def distance(cell):
            return min((cell[0] - x)**2 + (cell[1] - y)**2 for x, y in selected)
        point = max(available, key=lambda cell: (distance(cell), (cell[0]*761 + cell[1]*977 + seed) % 8191))
        selected.append(point)
        available.remove(point)
    return selected


def add_scene(source_path, destination, template, coordinates, respawn):
    tag, blocks = read_scene(source_path)
    old = dict(blocks)[1]
    n, = struct.unpack_from('<I', old)
    assert 0 <= n < SINGLE_SPAWN_LIMIT and n + len(coordinates) < SINGLE_SPAWN_LIMIT
    existing_ids = [struct.unpack_from('<i', old, 4 + index * SINGLE_SPAWN_SIZE + 4)[0] for index in range(n)]
    assert len(set(existing_ids)) == n and all(0 <= ident < SINGLE_SPAWN_LIMIT for ident in existing_ids)
    first = max(existing_ids, default=0) + 1
    # The scene spawn-position validator begins at point 1. Preserve all
    # authored IDs and prefer appending above the original high-water mark.
    free_ids = [*range(first, SINGLE_SPAWN_LIMIT),
                *(ident for ident in range(1, first) if ident not in existing_ids)]
    assert len(free_ids) >= len(coordinates)
    records = []
    for ident, point in zip(free_ids, coordinates):
        row = bytearray(SINGLE_SPAWN_SIZE)
        struct.pack_into('<ii', row, 0, template, ident)
        struct.pack_into('<iii', row, 16, *point)
        struct.pack_into('<i', row, 56, 1)  # bCanDropItem
        struct.pack_into('<iiii', row, 60, 1, 1, respawn, respawn)
        records.append(row)
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(append_scn(source_path.read_bytes(), records))
    new_tag, new_blocks = read_scene(destination)
    assert new_tag == tag
    assert [(kind, data) for kind, data in blocks if kind != 1] == [
        (kind, data) for kind, data in new_blocks if kind != 1]
    new = dict(new_blocks)[1]
    assert new[4:len(old)] == old[4:]
    combined = [struct.unpack_from('<i', new, offset + 4)[0]
                for offset in range(4, len(new), SINGLE_SPAWN_SIZE)]
    assert len(set(combined)) == len(combined) and all(0 <= ident < SINGLE_SPAWN_LIMIT for ident in combined)


def map_source_entries(source, identities):
    for path in sorted((source / '游戏地图/怪物刷新/魔龙城').glob('*紧急任务.txt')):
        area = csharp_json(path)
        for rule in area['刷新列表']:
            template = identities.get(rule['怪物名字'])
            if template is not None:
                assert not area.get('禁止刷新') and not rule.get('定时刷新')
                yield template, path, area, rule


def stage_elements_boss(source, native, output, scenes, npc):
    dragon_boss = source / '游戏地图/怪物刷新/魔龙城/魔龙城-魔龙血域-魔龙教主-BOSS.txt'
    region = csharp_json(dragon_boss)
    assert region['所处地图'] == 244 and region['刷新列表'][0]['刷新数量'] == 1
    name = scenes[244]['ConfigName']
    reference_cells = points_for(region['范围坐标'], Terrain(native / 'scene' / name / (name + '.phx')))
    # Native GS deliberately ignores the position argument for 5283 and chooses
    # from all eligible wilderness in map 244.

    references = list((source / '游戏地图/怪物刷新').rglob('*元素之心*BOSS*'))
    assert len(references) == 1 and npc[2753]['DisplayName'] == 'Heart of Elements'
    element = csharp_json(references[0])
    rule, = element['刷新列表']
    assert element['所处地图'] == 119 and not element.get('禁止刷新')
    assert rule['怪物名字'] == '元素之心' and rule['刷新数量'] == 1
    slot, = rule['定时刷新']
    name = scenes[119]['ConfigName']
    assert name == 'MirDg27_4' and not scenes[119]['Script'] and int(scenes[119]['InitLineCount']) == 1
    scene_path = native / 'scene' / name / (name + '.scn')
    authored, = [point for point in scn(scene_path) if 2753 in point['templates']]
    assert authored['auto'] == authored['respawn'] == 0
    position, = points_for(element['范围坐标'], Terrain(scene_path.with_suffix('.phx'))).values()
    assert position[:2] == (authored['x'], authored['y'])
    x, y, z = (axis // 1024 for axis in position)
    # MS Lua's spawn_npc expects old coordinates and transforms to native cm.
    ox = round((x - 131072 + y) / 1.4142)
    oy = round((y - x + 131072) / 1.4142)
    assert abs(131072 + (ox - oy) * .7071 - x) < 2 and abs((ox + oy) * .7071 - y) < 2
    timer_path = native / 'script/activity/spawn_npc.lua'
    schedule = timer_path.read_text(encoding='utf-8-sig')
    assert re.search(r'npc\s*=\s*\{\s*2753\s*\}', schedule) is None
    assert schedule.rstrip().endswith('};')
    time = f'2026-12-07 {slot["小时"]:02}:{slot["分钟"]:02}:00 86400 36500'
    row = (
        f"{{ closed = false, npc = {{ 2753 }}, count = 1, time = '{time}',\n"
        '  notice_name = "元素之心", notice_map = "元素王座", pos = {\n'
        f'    {{ scene = 119, x = {ox}, y = {oy}, z = {z}, range = 0 }},\n'
        '}},\n'
    )
    before, close = schedule.rsplit('};', 1)
    out_timer = output / 'script/activity/spawn_npc.lua'
    out_timer.parent.mkdir(parents=True)
    raw = timer_path.read_bytes()
    enc = 'utf-8-sig' if raw.startswith(b'\xef\xbb\xbf') else 'utf-8'
    line_end = '\r\n' if b'\r\n' in raw else '\n'
    out_timer.write_bytes((before + row + '};' + close).replace('\n', line_end).encode(enc))
    return {'dragonLeader': {'template': 5283, 'map': 244, 'sourcePositions': len(reference_cells),
                              'existingWildernessPolicyUnchanged': True},
            'elementsHeart': {'template': 2753, 'map': 119, 'source': references[0].name,
                              'dailyAt': f'{slot["小时"]:02}:{slot["分钟"]:02}',
                              'nativePositionCm': [x, y, z], 'sourceMatchesNativeXY': True}}


def stage(source, client, native, output, drop_sync):
    output.mkdir(parents=True)
    output_cfg = output / 'bin/commonconfig'
    settings = native / 'setting'
    out_settings = output_cfg / 'setting'
    scene_meta = map_rows(settings / 'scene.txt')
    npc_meta, npc_rows = read(settings / 'npc.txt')
    npc = numeric_key(npc_rows, 'TemplateID')
    pattern_meta, pattern_rows = read(settings / 'npc_pattern.txt')
    patterns = numeric_key(pattern_rows, 'PatternID')
    client_npc = numeric_key(read(client / 'npc_green.txt', client=True)[1], 'TemplateID')
    client_patterns = numeric_key(read(client / 'npc_pattern_green.txt', client=True)[1], 'PatternID')
    ai = numeric_key(read(settings / 'new_ai.txt')[1], 'AIID')
    spell_ids = {row['SpellCommonAttribute.ID'] for row in read(settings / 'spell.txt')[1]}
    variants = {}
    names = {}
    drop_root = source / 'Npc数据/怪物爆率'
    drop_path = drop_root / '魔龙城'
    source_mobs = source / 'Npc数据/怪物数据'
    for template, (model_id, spell_id) in FAMILIES.items():
        mobs = list(source_mobs.rglob(f'{template}-*.txt'))
        assert len(mobs) == 1
        source_actor = csharp_json(mobs[0])
        name = source_actor['怪物名字']
        donor = client_npc[template]
        assert int(donor['TemplateID']) == source_actor['怪物编号'] == template
        assert int(donor['Level']) == source_actor['怪物等级']
        assert donor['DisplayName'] == name and donor['AvatarTemplate'] == npc[model_id]['AvatarTemplate']
        assert not source_actor.get('概率触发技能') and source_actor.get('主动攻击目标')
        matching_spells = list((source / '技能数据/技能数据/电脑技能').glob(
            f'{spell_id}-0-{source_actor["普通攻击技能"]}*.txt'))
        assert len(matching_spells) == 1 and str(spell_id) in spell_ids
        behavior = ai[int(npc[model_id]['AIData'])]
        assert int(behavior['NormalSpell1']) == spell_id and behavior['ScriptName'] == '1137'
        variant = npc[model_id] | {key: donor[key] for key in (
            'Index', 'BodyType', 'TemplateID', 'NameID', 'Level', 'DisplayName', 'Quality', 'ActorType',
            'AvatarTemplate', 'ClientTemplateID', 'NPCIcon', 'HUDDisplayIcon',
        )} | {
            'Pattern': str(template), 'BigDropInterval': '0', 'CorpseTime': str(source_actor['尸体保留时长']),
        }
        native_attribs = patterns[int(npc[model_id]['Pattern'])]
        source_attribs = client_patterns[template]
        pattern = native_attribs | {key: source_attribs[key] for key in native_attribs if
                                   key.startswith('cat') and source_attribs.get(key)} | {
            'Index': f'PhyType.NewNpcType_{template}', 'Description': name, 'TemplateID': str(template),
            'PatternID': str(template), 'Exp': str(source_actor['怪物提供经验']),
        }
        assert template not in npc and template not in patterns
        npc_rows.append(variant)
        pattern_rows.append(pattern)
        drop_matches = list(drop_root.rglob(f'{name}.txt'))
        assert len(drop_matches) == 1
        source_drop = drop_matches[0]
        assert source_drop.read_text(encoding='utf-8-sig').strip() == f'#CALL {COMMON_DROP}.txt'
        variants[template] = {'name': name, 'familyNpc': model_id, 'ai': int(variant['AIData']),
                              'spell': spell_id, 'baseExp': int(pattern['Exp']), 'source': mobs[0].name}
        names[name] = template
        if name.endswith('破甲兵'):
            names[name[:-1]] = template

    write_table(out_settings / 'npc.txt', npc_meta, npc_rows)
    write_table(out_settings / 'npc_pattern.txt', pattern_meta, pattern_rows)
    placed = set()
    for template, path, area, rule in map_source_entries(source, names):
        assert template not in placed
        placed.add(template)
        map_id = area['所处地图']
        scene_name = scene_meta[map_id]['ConfigName']
        relative = Path('scene') / scene_name / f'{scene_name}.scn'
        src_scene = native / relative
        terrain = Terrain(src_scene.with_suffix('.phx'))
        candidates = points_for(area['范围坐标'], terrain)
        occupied = {(point['x'] // 131072, point['y'] // 131072) for point in scn(src_scene) if point['auto']}
        selected = evenly_spaced(candidates, rule['刷新数量'], occupied, template)
        respawn = rule['复活间隔'] * 60 * 1000
        assert respawn > 0
        add_scene(src_scene, output_cfg / relative, template, [candidates[cell] for cell in selected], respawn)
        variants[template].update(map=map_id, scene=scene_name, sourcePositions=len(candidates),
                                  reference=path.name, count=len(selected), respawnMs=respawn,
                                  selectedCells=selected,
                                  firstNativePosition=candidates[selected[0]])
    assert placed == FAMILIES.keys()

    bosses = stage_elements_boss(source, native, output_cfg, scene_meta, npc)

    for name in ('item.txt', 'item_armor.txt', 'drop_npc_id.txt', 'drop_group.txt'):
        shutil.copyfile(settings / name, out_settings / name)
    # Import once using the existing editor. The source table reference is identical
    # for all twelve variants, so every new monster shares the imported slot list.
    subprocess.run(['dotnet', str(drop_sync), '--sync-batch', str(drop_path),
                    str(output / 'bin'), '3320', '1'], check=True)
    report = drop_sync.parent / 'sync-batch-result.txt'
    shutil.copyfile(report, output / 'drop-sync-result.txt')
    npc_drops_meta, npc_drops = read(out_settings / 'drop_npc_id.txt')
    donor_drops = numeric_key(npc_drops, 'NpcTemplateID')[3320]
    drop_meta, edited = read(out_settings / 'drop_group.txt')
    _, original = read(settings / 'drop_group.txt')
    existing = {int(row['DropGroupID']) for row in original}
    added = [row for row in edited if int(row['DropGroupID']) not in existing]
    assert [row for row in edited if int(row['DropGroupID']) in existing] == original
    old_group_ids = sorted({int(row['DropGroupID']) for row in added})
    first = max(GROUP_END, max(existing) + 1)
    translated = {ident: first + index for index, ident in enumerate(old_group_ids)}
    assert translated
    for row in added:
        row['DropGroupID'] = str(translated[int(row['DropGroupID'])])
    for column, old_id in donor_drops.items():
        if column.startswith('DropGroupID') and int(old_id or 0):
            donor_drops[column] = str(translated[int(old_id)])
    write_table(out_settings / 'drop_group.txt', drop_meta, original + added)
    for variant in FAMILIES:
        if variant == 3320:
            continue
        npc_drops.append(dict(donor_drops, NpcTemplateID=str(variant), Index=f'SwvenDragon{variant}'))
    write_table(out_settings / 'drop_npc_id.txt', npc_drops_meta, npc_drops)
    (out_settings / 'item.txt').unlink()
    (out_settings / 'item_armor.txt').unlink()
    files = {p.relative_to(output).as_posix(): sha(p.read_bytes()) for p in output_cfg.rglob('*') if p.is_file()}
    (output / 'manifest.json').write_text(json.dumps({
        'variants': variants, 'bosses': bosses, 'dropGroupIdTranslations': translated,
        'files': files,
    }, ensure_ascii=False, indent=2), encoding='utf-8')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--client', type=Path, required=True)
    parser.add_argument('--native', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--drop-sync-dll', type=Path, required=True)
    args = parser.parse_args()
    stage(args.source, args.client, args.native, args.output, args.drop_sync_dll)


if __name__ == '__main__':
    main()
