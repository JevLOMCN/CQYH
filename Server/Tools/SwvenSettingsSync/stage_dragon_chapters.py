"""Stage the verified Green chapter encounters on their native maps."""
from argparse import ArgumentParser
import json
from pathlib import Path
import re
import struct

from audit_settings import sha
from generate_elite_catalog import extend_catalog, generate
from stage_dragon_variants import csharp_json
from stage_green_harvest import numeric_key, read, write_table
from stage_portals import Terrain, parse_gmi, point as client_world_point
from stage_quest_alignment import QUEST_KEY, integer, keyed, native_scalar_columns, staged_row
from stage_green_quest_groups import apply_rows, verify_rows

from audit_world_services import scn
from stage_world_npcs import append_scn


BOSSES = (
    (115, 2542, '龙耀雪山-龙栖峰-龙裔霸主-BOSS.txt', 905, 5283,
     ((5705, 10000, 2300), (5707, 4000, 12000), (5710, 5000, 9000))),
    (126, 2730, '巨龙之巅-魔火龙-BOSS.txt', 905, 5283,
     ((4101, 10000, 2500), (4103, 6500, 10000), (4105, 4000, 8000), (4106, 4000, 15000))),
)
CRAB_MAPS = {136: 1529, 137: 1526}
CRAB_ID = 1527
CRAB_PATTERN = 2512
CRAB_RESPAWN_MS = 30 * 60 * 1000
NODE_ID = 2733
NODE_MAPS = tuple(range(113, 118))
NODE_RESPAWN_MS = 4 * 60 * 60 * 1000
PATTERN_ATTRIBUTES = {
    2: 'catPhyDef', 3: 'catMaxPhyDef', 4: 'catMagDef', 5: 'catMaxMagDef',
    6: 'catPhyAtk', 7: 'catMaxPhyAtk', 8: 'catMagAtk', 9: 'catMaxMagAtk',
    16: 'catMaxHp', 17: 'catMaxMp', 20: 'catAccurate', 21: 'catAgility',
    37: 'catHpRecovery',
}
COMMON_DROPS = {
    2542: (2753, {'强效金创药', '强效魔法药', '强效太阳水', '金币', '银币'}),
    2730: (2753, {'强效金创药', '强效魔法药', '强效太阳水', '金币', '银币'}),
    1527: (1526, {'3600'}),
}


def show_name(row):
    return row['DisplayName'].removesuffix(row['TemplateID']).strip()


def valid_center(terrain, point):
    x, y, z = point
    if x % 1024 or y % 1024:
        x, y = x // 1024 * 1024, y // 1024 * 1024
    info = terrain.sample((x, y, z + 128 * 1024))
    if not info.get('present') or info['blocked'] or abs(info['groundHeight'] - z / 1024) > 128:
        return None
    return x, y, info['groundHeight'] * 1024


def choose_center(terrain, choices):
    # Central position makes the icon useful without depending on an isolated edge tile.
    candidates = {xy for point in choices if (xy := valid_center(terrain, point))}
    if not candidates:
        raise ValueError('No author-sourced walkable encounter position')
    cx = sum(p[0] for p in candidates) / len(candidates)
    cy = sum(p[1] for p in candidates) / len(candidates)
    return min(candidates, key=lambda p: ((p[0] - cx)**2 + (p[1] - cy)**2, p))


def copy_combat_row(donor, client, attack_range, pattern, ai, species=None):
    row = dict(donor)
    for key in ('Index', 'TemplateID', 'BodyType', 'GroupID', 'Level', 'Quality',
                'ActorType', 'ClientTemplateID', 'AvatarTemplate'):
        row[key] = client[key]
    for key in ('DisplayName', 'NameID'):
        row[key] = show_name(client)
    row.update(Pattern=str(pattern), AIData=str(ai), AIDataID=str(ai), AttackRange=str(attack_range),
               ReduceReputation='0', RivalForceID='-1', DefaultDialogText='', NPCScriptName='0')
    if species:
        row['SpeciesType'] = species
    return row


def build_ai(donor, label, template, spells, scan_range):
    row = dict.fromkeys(donor, '')
    row.update(AIDescription=label, AIID=str(template), ScriptName='default', WalkSpeed=donor['WalkSpeed'],
               RunSpeed=donor['RunSpeed'], WanderRange=donor['WanderRange'],
               WanderInterval=donor['WanderInterval'], ScanEnemyRange=str(scan_range),
               ChaseRange=donor['ChaseRange'], PreferDistance='256', ChaseThreshold='256', GlobalCDTime='1000')
    for n, (spell, chance, cooldown) in enumerate(spells, 1):
        row.update({f'NormalSpell{n}': str(spell), f'NormalSpell{n}Chance': str(chance),
                    f'NormalSpell{n}CDTime': str(cooldown), f'SelfHpPercent{n}': '10000'})
    return row


def append_spawn(common, output, scene, npc, position, respawn, drops):
    config = scene['ConfigName']
    relative = Path('scene') / config / (config + '.scn')
    old_path = common / relative
    points = scn(old_path)
    known = {int(p['id']) for p in points if p['kind'] == 'single'}
    identity = next(i for i in range(1, 1024) if i not in known)
    occupied = {(p['x'], p['y']) for p in points if p['kind'] == 'single'}
    if position[:2] in occupied:
        raise ValueError(f'Cannot stack elite on the single-spawn point in {config}')
    record = bytearray(148)
    struct.pack_into('<ii', record, 0, npc, identity)
    struct.pack_into('<iii', record, 16, *position)
    struct.pack_into('<iiiii', record, 56, drops, 1, 1, respawn, respawn)
    staged = output / relative
    staged.parent.mkdir(parents=True, exist_ok=True)
    staged.write_bytes(append_scn(old_path.read_bytes(), [record]))
    spawned, = [p for p in scn(staged) if npc in p['templates']]
    assert spawned['auto'] == 1 and spawned['respawn'] == 1
    return spawned


def stage_quests(common, client, output, quest_data_code, scenes):
    path = common / 'setting/quest.txt'
    info, prior = keyed(path, False, QUEST_KEY)
    _, published = keyed(client / 'quest.txt', True, QUEST_KEY)
    _, green = keyed(client / 'quest_green.txt', True, QUEST_KEY)
    scalars = native_scalar_columns(quest_data_code)
    additions = {}
    requirements = ((10000180, 492, NODE_ID, 0, 6536, 125, 550000),
                    (10000199, 10000180, 2730, 126, 6692, 143, 750000))
    for quest, previous, target, target_map, finisher, finish_map, experience in requirements:
        row = green[quest]
        assert row == published[quest] and quest not in prior
        assert previous in prior or previous in additions
        assert all(integer(row, key) == value for key, value in {
            'StartNPCNew': 6536, 'StartNPCMap': 125, 'FinishNpcNew': finisher, 'QuestType': 5,
            'PreQuestTempID1': previous, 'MaxCompleteCount': 1, 'ResetType': 0, 'AwardExp': experience,
            'CheckKillNpc.CheckKillNpcNew1': target, 'CheckKillNpc.CheckKillNpcMap1': target_map,
            'CheckKillNpc.CheckKillNpcCnt1': 1, 'QuestTeleportCan': 0, 'QuestTeleportCostID': 0,
        }.items())
        for mapid, npc in [(125, 6536), (finish_map, finisher)]:
            name = scenes[mapid]['ConfigName']
            points = scn(common / 'scene' / name / (name + '.scn'))
            assert any(npc in p['templates'] and p['auto'] for p in points), (mapid, npc)
        if quest == 10000199:
            assert integer(row, 'AwardItem.AwardItemID1') == 80003
            assert integer(row, 'AwardItem.AwardItemCnt1') == 2
            assert any(x['ID'] == '80003' for x in read(common / 'setting/item.txt')[1])
        additions[quest] = staged_row(row, None, info['headers'], scalars)
    result = apply_rows(path, QUEST_KEY, {}, additions.values())
    dest = output / 'setting/quest.txt'
    assert result.startswith(path.read_bytes())
    dest.write_bytes(result)
    verify_rows(dest, QUEST_KEY, prior, {}, additions)
    metadata_path = Path('setting/ws_quest_teleports.txt')
    old = (common / metadata_path).read_bytes()
    new, count = re.subn(rb'(?m)(?<=^# ServerQuestSha256=)' + info['sha256'].encode('ascii'),
                         sha(result).encode('ascii'), old)
    if count != 1:
        raise ValueError('Active quest teleport metadata does not match native quest table')
    (output / metadata_path).write_bytes(new)
    return requirements


def add_drops(common, output):
    path = common / 'setting/drop_npc_id.txt'
    source, rows = read(path)
    existing = numeric_key(rows, 'NpcTemplateID')
    group_rows = read(common / 'setting/drop_group.txt')[1]
    active_groups = {row['DropGroupID'] for row in group_rows if row['Enabled'] == '1' and int(row['Weight'] or 0)}
    audit = {}
    for template, (parent, names) in COMMON_DROPS.items():
        if template in existing:
            raise ValueError(f'Drops already defined for {template}; review them explicitly')
        donor = existing[parent]
        row = dict.fromkeys(donor, '')
        row.update(NpcTemplateID=str(template), npcname={2542: '龙裔霸主', 2730: '魔火龙', 1527: '镔锤蟹将'}[template])
        limit = set()
        groups = []
        for k in range(1, 129):
            label, group = donor[f'GroupName{k}'], donor[f'DropGroupID{k}']
            if label not in names or label in limit or group not in active_groups:
                continue
            n = len(groups) + 1
            row.update({f'GroupName{n}': label, f'DropGroupID{n}': group, f'DropChance{n}': donor[f'DropChance{k}']})
            limit.add(label)
            groups.append((label, group, donor[f'DropChance{k}']))
        if not groups:
            raise ValueError(f'No confirmed existing drop groups for {template}')
        audit[template] = groups
        rows.append(row)
    write_table(output / 'setting/drop_npc_id.txt', source, rows)
    return audit


def stage_portals(runtime, bin_output, scenes, gmi, terrains):
    index = runtime / 'ws-teleport-link-map.txt'
    old = (runtime / 'commonconfig/scene/teleports.bin').read_bytes()
    assets, maps, links = parse_gmi(gmi)
    header, source_hash, old_hash, comment, *body = index.read_text('ascii').splitlines()
    assert header == '# WS_TELEPORT_LINK_MAP_V1'
    assert old_hash == '# TeleportsSha256=' + sha(old)
    assert source_hash == '# GlobalMapsInfosSha256=' + assets
    bindings = {(int(scene), int(link)): int(point) for scene, link, point in
                (row.split('\t') for row in body if row and not row.startswith('#'))}
    records = list(struct.iter_unpack('<12i', old[4:]))
    positions = {(record[1], record[0]): n for n, record in enumerate(records)}
    assert len(records) == len(positions) == struct.unpack_from('<I', old)[0]
    chapter_maps = frozenset(terrains)
    checked = []
    changed = []
    for link in links:
        if link['invalid'] or not all(link[key] in maps for key in ('fromMap', 'toMap')):
            continue
        src, dst = (maps[link[key]]['id'] for key in ('fromMap', 'toMap'))
        if src not in chapter_maps and dst not in chapter_maps:
            continue
        ident = bindings[src, link['clientLink']]
        address = positions[src, ident]
        row = records[address]
        assert row[6] == dst and ident != 20 and row[2] > 0
        for scene in (src, dst):
            if scene not in terrains:
                config = scenes[scene]['ConfigName']
                terrains[scene] = Terrain(runtime / 'commonconfig/scene' / config / (config + '.phx'))
        target = terrains[dst].sample(row[7:10])
        if not target.get('present') or target['blocked']:
            raise ValueError(f'Chapter portal {src}/{link["clientLink"]} has no valid destination')
        if abs(target['z'] - target['groundHeight']) > 256:
            assert (src, dst, link['clientLink']) == (116, 115, 2)  # Ice cave exit lands under the mountain floor
            new_z = target['groundHeight'] * 1024
            projected = terrains[dst].sample((*row[7:9], new_z))
            assert projected['present'] and not projected['blocked'] and projected['groundHeight'] == target['groundHeight']
            changed.append({'scene': src, 'clientLink': link['clientLink'], 'destination': dst,
                            'targetBeforeCm': target['z'], 'targetAfterCm': target['groundHeight']})
            records[address] = (*row[:9], new_z, *row[10:])
        checked.append((src, link['clientLink'], ident, dst))
    assert len(checked) == 29 and len(changed) == 1
    result = old[:4] + b''.join(struct.pack('<12i', *row) for row in records)
    new_teleports = bin_output / 'commonconfig/scene/teleports.bin'
    new_teleports.write_bytes(result)
    new_index = bin_output / index.name
    new_index.write_bytes(('\r\n'.join([header, source_hash, '# TeleportsSha256=' + sha(result),
                                        comment, *body]) + '\r\n').encode('ascii'))
    return {'checked': checked, 'newDestinationHeights': changed, 'linkMapBaseline': sha(index.read_bytes()),
            'linkMapCandidate': sha(new_index.read_bytes())}


def stage_chapters(runtime, client, reference, initial_catalog, scene_code, output, gmi, maps_export, quest_data_code):
    output.mkdir(parents=True, exist_ok=False)
    common = runtime / 'commonconfig'
    payload = output / 'runtime/bin/commonconfig'
    npc_info, npc_rows = read(common / 'setting/npc.txt')
    native = numeric_key(npc_rows, 'TemplateID')
    members = numeric_key(read(client / 'npc_green.txt', client=True)[1], 'TemplateID')
    all_scenes = {int(r['SceneID']): r for r in read(common / 'setting/scene.txt')[1] if r['SceneID'].isdigit()}
    chapter_maps = {*range(113, 120), 125, 126, *range(135, 140), 230}
    terrains = {scene: Terrain(common / 'scene' / name / (name + '.phx'))
                for scene, row in all_scenes.items() if scene in chapter_maps for name in [row['ConfigName']]}
    pattern_info, patterns = read(common / 'setting/npc_pattern.txt')
    pattern_ids = numeric_key(patterns, 'PatternID')
    ai_info, ai_rows = read(common / 'setting/new_ai.txt')
    ai = numeric_key(ai_rows, 'AIID')
    assert (common / 'script/newai/default/main.lua').is_file()
    spells = {int(row['SpellCommonAttribute.ID']) for row in read(common / 'setting/spell.txt')[1]
              if row['SpellCommonAttribute.ID'].isdigit()}
    spawn_file = Path('script/activity/spawn_npc.lua')
    old_lua = (common / spawn_file).read_bytes()
    lines = [b'', b'-- Dragon chapter encounters, timed by the same activity table as their notices.']
    audit = {'bosses': [], 'elites': [], 'drops': add_drops(common, payload)}
    for scene, template, filename, donor_pattern, donor_ai, rotation in BOSSES:
        assert not any(template in collection for collection in (native, ai, pattern_ids))
        assert {skill[0] for skill in rotation} <= spells
        evidence = csharp_json(reference / '游戏地图/怪物刷新/龙耀崖' / filename)
        entry, = evidence['刷新列表']
        timing, = entry['定时刷新']
        assert evidence['所处地图'] == scene and entry['刷新数量'] == 1 and not evidence.get('禁止刷新')
        pick = []
        for cell in sorted({tuple(map(int, p.split(','))) for p in evidence['范围坐标']}):
            x, y = ((axis - 1) * 128 + 64 for axis in cell)
            point = (x * 1024, y * 1024, 65536 * 1024)
            ground = terrains[scene].sample(point)
            if ground.get('present') and not ground['blocked']:
                pick.append((*point[:2], ground['groundHeight'] * 1024))
        position = choose_center(terrains[scene], pick)
        x, y, z = (v // 1024 for v in position)
        name = show_name(members[template])
        map_name = all_scenes[scene]['MapDisplayName']
        title = f'2026-12-01 {timing["小时"]:02}:{timing.get("分钟", 0):02}:00 86400 3650'
        lines.append(f'SPAWN_NPC[#SPAWN_NPC + 1] = {{ closed = false, npc = {{ {template} }}, count = 1, time = "{title}",'.encode('utf8'))
        lines.append(f'    notice_name = "{name}", notice_map = "{map_name}", pos = {{ {{ scene = {scene}, x = {x}, y = {y}, z = {z}, range = 0 }} }} }};'.encode('utf8'))
        stats = reference / 'Npc数据/怪物数据/龙耀崖' / f'{template}-{entry["怪物名字"]}.txt'
        values = csharp_json(stats)
        assert values['怪物编号'] == template and values['怪物等级'] == int(members[template]['Level'])
        npc = copy_combat_row(native[5283], members[template], 320, template, template)
        npc.update(CorpseTime=str(values['尸体保留时长']), RespawnTimeMin='0', RespawnTimeMax='0')
        npc_rows.append(npc)
        stat = dict(pattern_ids[donor_pattern], Index=f'PhyType.GreenChapter_{template}', TemplateID=str(template),
                    PatternID=str(template), Description=name, Exp=str(values['怪物提供经验']))
        stat.update({PATTERN_ATTRIBUTES[a['属性']]: str(a['数值']) for a in values['怪物基础'] if a['属性'] in PATTERN_ATTRIBUTES})
        patterns.append(stat)
        ai_rows.append(build_ai(ai[donor_ai], name, template, rotation, values['怪物仇恨范围'] * 128))
        audit['bosses'].append({'template': template, 'map': scene, 'positionCm': [x,y,z],
                                'schedule': title, 'region': str(filename), 'attributes': stats.name, 'spells': rotation})

    assert not any(CRAB_ID in collection for collection in (native, ai))
    crab_spells = ((5191, 10000, 2400), (5192, 4000, 8500))
    assert {spell[0] for spell in crab_spells} <= spells
    crab = copy_combat_row(native[2731], members[CRAB_ID], 220, CRAB_PATTERN, CRAB_ID, native[1526]['SpeciesType'])
    crab.update(ForceID=native[1526]['ForceID'], RespawnTimeMin=str(CRAB_RESPAWN_MS),
                RespawnTimeMax=str(CRAB_RESPAWN_MS))
    npc_rows.append(crab)
    ai_rows.append(build_ai(ai[5283], show_name(members[CRAB_ID]), CRAB_ID, crab_spells, 768))
    for scene, population in CRAB_MAPS.items():
        config = all_scenes[scene]['ConfigName']
        points = scn(common / 'scene' / config / (config + '.scn'))
        nearby = [(p['x'], p['y'], p['z']) for p in points if p['auto'] and population in p['templates']]
        position = choose_center(terrains[scene], nearby)
        spawn = append_spawn(common, payload, all_scenes[scene], CRAB_ID, position, CRAB_RESPAWN_MS, True)
        audit['elites'].append({'template': CRAB_ID, 'map': scene, 'scnPoint': spawn,
                                'patternDonor': 2731, 'respawnMilliseconds': CRAB_RESPAWN_MS, 'spells': crab_spells})

    # The chapter quest credits ID 2733 on any of the five zones. The three
    # variant IDs belong to elemental effects, so they must not replace the quest target.
    node_stats_file, = (reference / 'Npc数据/怪物数据').rglob('2733-元素节点.txt')
    node_stats = csharp_json(node_stats_file)
    assert node_stats['怪物编号'] == NODE_ID and node_stats['怪物等级'] == int(members[NODE_ID]['Level'])
    assert 4120 in spells and not any(NODE_ID in collection for collection in (native, ai, pattern_ids))
    node = copy_combat_row(native[2731], members[NODE_ID], 768, NODE_ID, NODE_ID)
    node.update(CorpseTime=str(node_stats['尸体保留时长']), ReviveTime='0',
                RespawnTimeMin=str(NODE_RESPAWN_MS), RespawnTimeMax=str(NODE_RESPAWN_MS))
    npc_rows.append(node)
    stat = dict(pattern_ids[CRAB_PATTERN], Index=f'PhyType.GreenChapter_{NODE_ID}', TemplateID=str(NODE_ID),
                PatternID=str(NODE_ID), Description=show_name(members[NODE_ID]), Exp=str(node_stats['怪物提供经验']))
    stat.update({PATTERN_ATTRIBUTES[a['属性']]: str(a['数值']) for a in node_stats['怪物基础'] if a['属性'] in PATTERN_ATTRIBUTES})
    patterns.append(stat)
    node_ai = build_ai(ai[5283], show_name(members[NODE_ID]), NODE_ID, ((4120, 10000, 2400),), 768)
    node_ai.update(WalkSpeed='0', RunSpeed='0', WanderRange='0', WanderInterval='0',
                  PreferDistance='768', ChaseThreshold='768', ChaseRange='768')
    ai_rows.append(node_ai)
    audit['nodes'] = []
    for scene in NODE_MAPS:
        config = all_scenes[scene]['ConfigName']
        sidecar = maps_export / (config + '.navipoints')
        xyz, = re.findall(r'<NaviPoint [^>]*DisplayName="元素节点" Position="([^"]+)"', sidecar.read_text('utf-8-sig'))
        p = client_world_point(*(float(axis.split('=')[1]) for axis in xyz.split()))
        ground = terrains[scene].sample(p)
        assert ground['present'] and not ground['blocked'] and abs(ground['z'] - ground['groundHeight']) < 128
        position = (*p[:2], ground['groundHeight'] * 1024)
        spawn = append_spawn(common, payload, all_scenes[scene], NODE_ID, position, NODE_RESPAWN_MS, False)
        audit['nodes'].append({'map': scene, 'scnPoint': spawn, 'respawnMilliseconds': NODE_RESPAWN_MS, 'sidecar': sidecar.name})
    write_table(payload / 'setting/npc.txt', npc_info, npc_rows)
    write_table(payload / 'setting/npc_pattern.txt', pattern_info, patterns)
    write_table(payload / 'setting/new_ai.txt', ai_info, ai_rows)
    (payload / spawn_file).parent.mkdir(parents=True, exist_ok=True)
    (payload / spawn_file).write_bytes(old_lua.rstrip(b'\r\n') + b'\r\n' + b'\r\n'.join(lines) + b'\r\n')
    audit['portals'] = stage_portals(runtime, payload.parent, all_scenes, gmi, terrains.copy())
    audit['quests'] = stage_quests(common, client, payload, quest_data_code, all_scenes)
    client_output = output / 'client-catalog'
    scheduled = [(item['map'], item['template']) for item in audit['bosses']]
    catalog, aliases = extend_catalog(initial_catalog, common, client / 'npc_green.txt',
                                      scene_code, client_output, overlay=payload, schedules=scheduled)
    generate(catalog, output / 'ws_elite_catalog.generated.h', aliases)
    assert all((scene, template, 0) not in aliases for scene, template in scheduled + [(s, CRAB_ID) for s in CRAB_MAPS])
    audit['files'] = [{'relative': p.relative_to(payload).as_posix(),
                       'candidate': sha(p.read_bytes()),
                       'native': sha((common / p.relative_to(payload)).read_bytes())}
                      for p in sorted(payload.rglob('*')) if p.is_file()]
    (output / 'deployment-inputs.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2) + '\n', encoding='utf8')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    for name in ('runtime', 'client', 'reference', 'initial_catalog', 'scene_code', 'output', 'gmi',
                 'maps_export', 'quest_data_code'):
        parser.add_argument('--' + name.replace('_', '-'), type=Path, required=True)
    args = parser.parse_args()
    stage_chapters(**vars(args))
