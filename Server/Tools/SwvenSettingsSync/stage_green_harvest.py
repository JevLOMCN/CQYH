"""Stage Green harvest rewards from the exported client data and native scene sidecars."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import struct

from audit_settings import table, sha
from stage_settings import serialize

GROUP_FIRST = 1350000000
UNIVERSAL_FIRST = 1360000000
GROUP_END = 1370000000
ALL_PROFESSIONS = 127
PROFESSION_COUNT = 7
GROUP_STRIDE = PROFESSION_COUNT + 1
DOODAD_BLOCK = 3
CRAFT_FRAGMENTS = {113452, 113454, 113456}
NATIVE_DOODAD_FIELDS = {
    'ScriptName': '', 'CostItem': '0', 'RequireItemID': '0', 'SpawnNpcID': '0',
    'SpawnNpcChance': '0', 'AuraID': '0', 'LifeTime': '0',
}


def read(path, *, client=False):
    source = table(path, client=client)
    if not client and source['badRows']:
        raise ValueError(f'{path}: native table has malformed rows')
    return source, [dict(zip(source['headers'], row, strict=True)) for row in source['rows']]


def numeric_key(rows, key):
    result = {}
    for row in rows:
        if not row[key].isdigit():
            continue
        ident = int(row[key])
        if ident in result:
            raise ValueError(f'Duplicate {key}={ident}')
        result[ident] = row
    return result


def write_table(path, source, rows):
    path.parent.mkdir(parents=True, exist_ok=True)
    converted = [[row[h] for h in source['headers']] for row in rows]
    path.write_bytes(serialize({**source, 'rows': converted}))
    checked, _ = read(path)
    assert checked['rows'] == converted


def collect_variants(rows, valid_items, group):
    weighted = Counter()
    disabled = []
    for row in rows:
        if row['Enabled'] == '0':
            disabled.append(int(row['Item']))
            continue
        item, weight, low, high, fit = (int(row[k]) for k in ('Item', 'Weight', 'CountMin', 'CountMax', 'FitClass'))
        if not weight:
            continue
        if row['Enabled'] != '1' or item not in valid_items or not (
                0 < weight and 1 <= low <= high and 0 <= fit <= ALL_PROFESSIONS):
            raise ValueError(f'Invalid item {item} in Green harvest group {group}')
        if fit:
            weighted[item, low, high, fit] += weight
    if not weighted:
        return {}, {'disabledItems': disabled}

    # Merge identical rows by weight, including those which only become identical
    # after the selected profession is applied.
    universal = all(key[3] == ALL_PROFESSIONS for key in weighted)
    variants = {}
    for profession in ([None] if universal else range(PROFESSION_COUNT)):
        pool = Counter()
        for (item, low, high, fit), weight in weighted.items():
            if profession is None or fit & (1 << profession):
                pool[item, low, high] += weight
        if len(pool) > 64 or sum(pool.values()) > 0x7fffffff:
            raise ValueError(f'Green harvest group {group} exceeds native limits in {profession}')
        # A deliberately empty profession pool is disabled rather than rerolled.
        variants[profession] = pool
    return variants, {'disabledItems': disabled}


def resolve_rewards(native, client, out):
    template_meta, template_rows = read(native / 'doodad.txt')
    templates = numeric_key(template_rows, 'ID')
    source_templates = numeric_key(read(client / 'doodad.txt', client=True)[1], 'ID')
    reward_source = numeric_key(read(client / 'doodad_drop_data_green.txt', client=True)[1], 'DoodadTemplateID')
    reward_meta, reward_rows = read(native / 'doodad_drop_data.txt')
    old_rewards = numeric_key(reward_rows, 'DoodadTemplateID')
    group_meta, group_rows = read(native / 'drop_group.txt')
    groups = defaultdict(list)
    for row in read(client / 'drop_group_green.txt', client=True)[1]:
        groups[int(row['DropGroupID'])].append(row)
    assert all(not GROUP_FIRST <= int(row['DropGroupID']) < GROUP_END for row in group_rows)

    item_meta, item_rows = read(native / 'item.txt')
    regular_items = numeric_key(item_rows, 'ID')
    armour = numeric_key(read(native / 'item_armor.txt')[1], 'ID')
    client_items = numeric_key(read(client / 'item.txt', client=True)[1], 'ID')
    recipes_meta, recipe_rows = read(native / 'compose.txt')
    recipes = numeric_key(recipe_rows, 'FormulaID')
    client_recipes = numeric_key(read(client / 'Compose_green.txt', client=True)[1], 'FormulaID')
    for ident in sorted(CRAFT_FRAGMENTS):
        recipe = client_recipes[ident]
        assert int(recipe['ResultItem']) in armour and int(recipe['ItemID1']) == ident
        if ident not in regular_items:
            regular_items[ident] = {key: client_items[ident].get(key, '') for key in item_meta['headers']}
            regular_items[ident].update(Storage='1', UsedStatus='0', CanUseInArena='0', GroupCoolDown='')
            item_rows.append(regular_items[ident])
        if ident not in recipes:
            recipe_rows.append({key: recipe[key] for key in recipes_meta['headers']})
    valid_items = regular_items.keys() | armour.keys() | {0, 1}

    all_slots = {}
    absent_templates = []
    for ident, source in sorted(reward_source.items()):
        if not ident:
            continue
        if source['SceneDifficultyClient'] != '1':
            raise ValueError(f'Green doodad {ident}: unexpected scene difficulty')
        if ident not in templates and ident not in source_templates:
            absent_templates.append(ident)
            continue
        if ident not in templates:
            row = {key: source_templates[ident].get(key, '') for key in template_meta['headers']}
            row.update(NATIVE_DOODAD_FIELDS)
            row['PackageFolder'] = row['Index'].split('.', 1)[0].removeprefix('Dt_')
            assert 0 < int(row['MinOperateCount']) <= int(row['MaxOperateCount']) <= 255
            assert len(row['DisplayName'].encode()) < 64
            templates[ident] = row
            template_rows.append(row)
        slots = []
        for slot in range(1, 17):
            group = int(source[f'DropGroupID{slot}'] or 0)
            chance = int(source[f'DropChance{slot}'] or 0)
            scale = int(source[f'MFScale{slot}'] or 0)
            assert 0 <= chance <= 1000000
            if group and chance:
                slots.append((slot, group, chance, scale))
        all_slots[ident] = slots

    native_groups = {}
    missing_groups = []
    pool_report = {}
    profession_next = GROUP_FIRST
    universal_next = UNIVERSAL_FIRST
    for group in sorted({g for slots in all_slots.values() for _, g, _, _ in slots}):
        if not groups[group]:
            missing_groups.append(group)
            continue
        variants, details = collect_variants(groups[group], valid_items, group)
        if not variants:
            missing_groups.append(group)
            continue
        if None in variants:
            base = universal_next
            universal_next += 1
        else:
            base = profession_next
            profession_next += GROUP_STRIDE
        assert profession_next <= UNIVERSAL_FIRST <= universal_next <= GROUP_END
        native_groups[group] = base
        pool_report[group] = {**details, 'base': base, 'variants': {}}
        for profession, pool in variants.items():
            pool_id = base if profession is None else base + profession + 1
            pool_report[group]['variants'][pool_id] = len(pool)
            if not pool:
                group_rows.append(dict.fromkeys(group_meta['headers'], '0') | {
                    'DropGroupID': str(pool_id), 'Item': '0', 'Weight': '1', 'CountMin': '1',
                    'CountMax': '1', 'desc': f'Green harvest {group} (no eligible profession rewards)',
                })
            for (item, low, high), weight in sorted(pool.items()):
                group_rows.append(dict.fromkeys(group_meta['headers'], '0') | {
                    'DropGroupID': str(pool_id), 'Enabled': '1', 'Item': str(item), 'Weight': str(weight),
                    'CountMin': str(low), 'CountMax': str(high), 'desc': f'Green harvest {group}',
                })

    results = {}
    for ident, slots in all_slots.items():
        selected = [(slot, native_groups[group], chance) for slot, group, chance, _ in slots if group in native_groups]
        results[ident] = {
            'name': templates[ident]['DisplayName'],
            'slots': len(selected),
            'unresolvedGroups': sorted({group for _, group, _, _ in slots if group not in native_groups}),
            'sourceMagicFindScale': {slot: scale for slot, group, _, scale in slots if group in native_groups and scale},
        }
        if not selected:
            continue
        row = old_rewards.get(ident)
        if row is None:
            row = dict.fromkeys(reward_meta['headers'], '0')
            row['Index'] = f'SwvenDoodad{ident}'
            reward_rows.append(row)
        row.update(DoodadTemplateID=str(ident), SceneDifficultyClient='1')
        for slot in range(1, 17):
            row[f'DropGroupID{slot}'] = row[f'DropChance{slot}'] = '0'
        for slot, group, chance in selected:
            row[f'DropGroupID{slot}'] = str(group)
            row[f'DropChance{slot}'] = str(chance)

    for name, meta, rows in (
            ('item.txt', item_meta, item_rows), ('compose.txt', recipes_meta, recipe_rows),
            ('doodad.txt', template_meta, template_rows), ('drop_group.txt', group_meta, group_rows),
            ('doodad_drop_data.txt', reward_meta, reward_rows)):
        write_table(out / name, meta, rows)
    expected_variants = {variant for group in pool_report.values() for variant in group['variants']}
    actual_variants = {int(row['DropGroupID']) for row in group_rows if GROUP_FIRST <= int(row['DropGroupID']) < GROUP_END}
    assert expected_variants == actual_variants
    return {'configured': results, 'missingTemplates': absent_templates, 'missingGroups': missing_groups,
            'pools': pool_report, 'fragmentRecipes': sorted(CRAFT_FRAGMENTS)}


def read_scene(path):
    data = path.read_bytes()
    tag, version, count = struct.unpack_from('<IIi', data)
    if version != 12:
        return None
    blocks = []
    cursor = 12 + count * 12
    for index in range(count):
        kind, size, offset = struct.unpack_from('<iii', data, 12 + 12 * index)
        assert offset == cursor and size >= 0 and offset + size <= len(data), path
        blocks.append((kind, data[offset:offset + size]))
        cursor += size
    assert cursor == len(data), path
    return tag, blocks


def read_groups(data):
    count, = struct.unpack_from('<i', data)
    assert 0 <= count < 64
    result = []
    offset = 4
    for _ in range(count):
        point_count, = struct.unpack_from('<i', data, offset + 84)
        assert 0 <= point_count < 512
        size = 88 + 16 * point_count
        group = data[offset:offset + size]
        assert len(group) == size
        result.append(group)
        offset += size
    assert offset == len(data)
    return result


def templates_of(group):
    return {struct.unpack_from('<i', group, cursor)[0] for cursor in range(20, 84, 8)} - {0}


def walkable_scene_grids(path):
    data = path.read_bytes()
    tag, version, _, _, count = struct.unpack_from('<4iI', data)
    assert tag == 0x70687978 and version == 10, path
    offset = 20 + 256 * (32 + 4)
    zones = {}
    for _ in range(count):
        x, y = struct.unpack_from('<HH', data, offset)
        grid_count, = struct.unpack_from('<i', data, offset + 36)
        assert 0 <= grid_count < 128, path
        zones[x, y] = (offset + 4, offset + 97)
        offset += 97 + 16 * (grid_count + 1)
    assert offset == len(data), path

    def walkable(x, y, z):
        if min(x, y, z + 131072) < 0:
            return False
        zone = zones.get((x // 524288, y // 524288))
        if zone is None:
            return False
        ground, grids = zone
        grid_slot = x // 131072 % 4 * 4 + y // 131072 % 4
        index, = struct.unpack_from('<H', data, ground + 2 * grid_slot)
        if not index:
            return False
        layer = (z + 131072) // 16384
        next_index = data[grids + 16 * index] & 127
        while next_index:
            heights, = struct.unpack_from('<I', data, grids + 16 * next_index + 12)
            if layer <= (heights & 4095):
                break
            index = next_index
            next_index = data[grids + 16 * index] & 127
        flags, = struct.unpack_from('<I', data, grids + 16 * index + 12)
        return not (flags & (1 << 28))
    return walkable


def write_scene(path, tag, blocks):
    cursor = 12 + len(blocks) * 12
    header = bytearray(struct.pack('<IIi', tag, 12, len(blocks)))
    for kind, block in blocks:
        header.extend(struct.pack('<iii', kind, len(block), cursor))
        cursor += len(block)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(header + b''.join(block for _, block in blocks))
    assert read_scene(path) == (tag, blocks)


def copy_scene_groups(native, donor, out, selected):
    report = {}
    excluded = {}
    placed = set()
    for path in sorted(donor.rglob('*.scn')):
        relative = path.relative_to(donor)
        target = native / relative
        if not target.is_file():
            continue
        source = read_scene(path)
        dest = read_scene(target)
        if not source or not dest:
            continue
        source_groups = read_groups(dict(source[1]).get(DOODAD_BLOCK, bytes(4)))
        original = read_groups(dict(dest[1]).get(DOODAD_BLOCK, bytes(4)))
        current = set().union(*(templates_of(group) for group in original))
        placed.update(current & selected)
        added = []
        details = []
        walkable = None
        for group in source_groups:
            ids = templates_of(group)
            _, concurrent, auto, respawn, interval = struct.unpack_from('<5i', group)
            point_count = (len(group) - 88) // 16
            if not auto or not ids or ids - selected or ids <= current:
                continue
            if not 0 < concurrent <= point_count or respawn not in (0, 1) or interval < 0:
                raise ValueError(f'Invalid harvest group in {relative}')
            if walkable is None:
                walkable = walkable_scene_grids(target.with_suffix('.phx'))
            invalid = [point for point in range(point_count)
                       if not walkable(*struct.unpack_from('<iii', group, 88 + 16 * point))]
            if invalid:
                excluded.setdefault(relative.as_posix(), []).append({'templates': sorted(ids), 'invalidPoints': invalid})
                continue
            added.append(struct.pack('<i', len(original) + len(added)) + group[4:])
            placed.update(ids)
            details.append({'templates': sorted(ids), 'points': point_count, 'concurrent': concurrent,
                            'respawnMs': interval if respawn else None})
        if not added:
            continue
        merged = original + added
        assert len(merged) < 64
        payload = struct.pack('<i', len(merged)) + b''.join(merged)
        had_block = DOODAD_BLOCK in dict(dest[1])
        blocks = [(kind, payload if kind == DOODAD_BLOCK else raw) for kind, raw in dest[1]]
        if not had_block:
            blocks.append((DOODAD_BLOCK, payload))
        write_scene(out / relative, dest[0], blocks)
        report[relative.as_posix()] = {
            'before': sha(target.read_bytes()), 'after': sha((out / relative).read_bytes()), 'groups': details,
        }
    return {'updated': report, 'excludedByNativeGeometry': excluded, 'noScenePlacement': sorted(selected - placed)}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--client-config', type=Path, required=True)
    parser.add_argument('--donor-scene', type=Path, required=True)
    parser.add_argument('--native-commonconfig', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True)
    report = resolve_rewards(args.native_commonconfig / 'setting', args.client_config, args.output / 'setting')
    selected = {ident for ident, row in report['configured'].items() if row['slots']}
    report['scenes'] = copy_scene_groups(args.native_commonconfig / 'scene', args.donor_scene, args.output / 'scene', selected)
    (args.output / 'report.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    print(f'{len(selected)} harvest rewards, {len(report["pools"])} Green groups, '
          f'{len(report["scenes"]["updated"])} scene changes')


if __name__ == '__main__':
    main()
