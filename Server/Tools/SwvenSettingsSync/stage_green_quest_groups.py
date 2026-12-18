"""Restore reviewed Green quest groups and the matching Bairimen daily."""
from argparse import ArgumentParser
import json
from pathlib import Path
import re

from stage_quest_alignment import (
    QUEST_KEY, decode, integer, keyed, native_scalar_columns, range_of, sha, spawn_maps, staged_row,
)

GROUP_MEMBERS = {
    10102: (2454, 2455),
    10121: (2531, 2533),
    10122: (2536, 2537, 2538),
}
QUEST_GROUPS = {
    404: (10102, 102, 10),
    455: (10121, 113, 10),
    458: (10122, 113, 3),
    10000092: (10102, 102, 10),
}
DAILY = 10000092
KILL_GROUP = 'CheckKillNpc.CheckKillNpcGroupId1'
KILL_TEMPLATE = 'CheckKillNpc.CheckKillNpcNew1'
KILL_COUNT = 'CheckKillNpc.CheckKillNpcCnt1'
KILL_MAP = 'CheckKillNpc.CheckKillNpcMap1'
FOLLOWUP_QUESTS = {10000091, 10000093, 10000121, 10000122, 10000123, 10000141, 10000142}


def apply_rows(source, key, changes, additions=()):
    info, before = keyed(source, False, key)
    if info['badRows']:
        raise ValueError(f'{source} contains misaligned rows')
    text, encoding = decode(source.read_bytes())
    columns = info['headers']
    key_column = columns.index(key)
    old_lines = text.splitlines(keepends=True)
    if not old_lines or not old_lines[-1].endswith('\n'):
        raise ValueError(f'{source} does not have a complete last line')

    replaced = set()
    for index, line in enumerate(old_lines[1:], 1):
        values = line.rstrip('\r\n').split('\t')
        if len(values) != len(columns) or not values[key_column].isascii() or not values[key_column].isdecimal():
            continue
        row_id = int(values[key_column])
        if row_id not in changes:
            continue
        edited = dict(zip(columns, values))
        edited.update(changes[row_id])
        old_lines[index] = '\t'.join(edited[column] for column in columns) + line[len(line.rstrip('\r\n')):]
        replaced.add(row_id)
    if replaced != changes.keys():
        raise ValueError(f'{source} is missing rows {changes.keys() - replaced}')
    newline = '\r\n' if text.endswith('\r\n') else '\n'
    old_lines.extend('\t'.join(row[column] for column in columns) + newline for row in additions)
    return ''.join(old_lines).encode(encoding)


def verify_rows(path, key, existing, changes, additions):
    info, actual = keyed(path, False, key)
    if info['badRows'] or actual.keys() != existing.keys() | additions.keys():
        raise ValueError(f'Unexpected record set after staging {path}')
    for row_id, row in existing.items():
        if actual[row_id] != row | changes.get(row_id, {}):
            raise ValueError(f'Unexpected field change in {path} row {row_id}')
    if any(actual[row_id] != row for row_id, row in additions.items()):
        raise ValueError(f'New rows in {path} did not round-trip')


def main(common, client_quests, client_npcs, daily_stage, source, output):
    native_npc_path = common / 'setting/npc.txt'
    native_quest_path = common / 'setting/quest.txt'
    staged_quest_path = daily_stage / 'quest.txt'
    _, base_npcs = keyed(client_npcs / 'npc.txt', True, 'TemplateID')
    _, green_npcs = keyed(client_npcs / 'npc_green.txt', True, 'TemplateID')
    _, native_npcs = keyed(native_npc_path, False, 'TemplateID')
    _, base_quests = keyed(client_quests / 'quest.txt', True, QUEST_KEY)
    _, green_quests = keyed(client_quests / 'quest_green.txt', True, QUEST_KEY)
    _, live_quests = keyed(native_quest_path, False, QUEST_KEY)
    staged_info, staged_quests = keyed(staged_quest_path, False, QUEST_KEY)
    if (staged_quests.keys() - live_quests.keys() != FOLLOWUP_QUESTS
            or not staged_quest_path.read_bytes().startswith(native_quest_path.read_bytes())):
        raise ValueError('The daily stage must contain the seven reviewed tasks on top of the live table')

    active, _ = spawn_maps(common, [])
    npc_changes = {}
    for group_id, members in GROUP_MEMBERS.items():
        found = []
        for template in members:
            base, green, native = base_npcs[template], green_npcs[template], native_npcs[template]
            if (base['Index'] != green['Index'] or base['Index'] != native['Index']
                    or integer(base, 'GroupID') != group_id or integer(green, 'GroupID') != group_id
                    or integer(native, 'GroupID') != 0 or native['DisplayName'] != green['DisplayName']):
                raise ValueError(f'Monster identity or group has changed: {template}')
            npc_changes[template] = {'GroupID': str(group_id)}
            found.extend(active[template])
        required_maps = {map_id for group, map_id, _ in QUEST_GROUPS.values() if group == group_id}
        if not required_maps <= set(found):
            raise ValueError(f'No enabled spawn on an objective map for group {group_id}')

    route_fields = ('StartType', 'FinishType', 'StartNPCNew', 'StartNPCMap', 'FinishNpcNew',
                    'PreQuestTempID1', 'PreQuestTempID2', 'AutoStartNextID')
    for qid, (group_id, map_id, count) in QUEST_GROUPS.items():
        green = green_quests[qid]
        if (green != base_quests[qid] or integer(green, KILL_GROUP) != group_id
                or integer(green, KILL_TEMPLATE) or integer(green, KILL_COUNT) != count
                or integer(green, KILL_MAP) != map_id):
            raise ValueError(f'Unverified Green objective for quest {qid}')
        if qid != DAILY and (
                integer(live_quests[qid], KILL_COUNT) != count
                or integer(live_quests[qid], KILL_MAP) != map_id
                or any(integer(live_quests[qid], key) != integer(green, key) for key in route_fields)):
            raise ValueError(f'The active quest has a different route or objective size: {qid}')
    if (integer(live_quests[404], KILL_TEMPLATE) != 2454 or integer(live_quests[404], KILL_GROUP)
            or any(integer(live_quests[qid], KILL_GROUP) != QUEST_GROUPS[qid][0] for qid in (455, 458))):
        raise ValueError('Active objectives no longer match the reviewed baseline')

    daily = green_quests[DAILY]
    if (range_of(DAILY) != 'repeat-native' or DAILY in staged_quests or integer(daily, 'StartNPCNew')
            or integer(daily, 'StartType') or integer(daily, 'FinishType')
            or integer(daily, 'FinishNpcNew') != 6606 or 102 not in active[6606]
            or integer(daily, 'PreQuestTempID1') != 407 or 407 not in staged_quests
            or integer(daily, 'ResetType') != 1 or integer(daily, 'QuestType') != 5
            or integer(daily, 'MaxCompleteCount') != 1 or integer(daily, 'QuestTeleportCan')
            or integer(daily, 'QuestTeleportCostID')
            or any(integer(daily, flag) for flag in ('CheckVersion', 'HideInVersion', 'CloseVersion'))):
        raise ValueError('The daily quest no longer matches the Bairimen series')
    projected = staged_row(daily, None, staged_info['headers'], native_scalar_columns(source))
    quest_changes = {404: {field: green_quests[404][field] for field in
                          (KILL_GROUP, KILL_TEMPLATE, 'QuestDescript', 'CheckKillNpc.Description1')}}
    if any('"' in value for value in list(projected.values()) + list(quest_changes[404].values())):
        raise ValueError('New quest prose requires a native quote review')

    output.mkdir(parents=True, exist_ok=True)
    npc_file = output / 'npc.txt'
    npc_file.write_bytes(apply_rows(native_npc_path, 'TemplateID', npc_changes))
    verify_rows(npc_file, 'TemplateID', native_npcs, npc_changes, {})
    quest_file = output / 'quest.txt'
    quest_bytes = apply_rows(staged_quest_path, QUEST_KEY, quest_changes, [projected])
    quest_file.write_bytes(quest_bytes)
    verify_rows(quest_file, QUEST_KEY, staged_quests, quest_changes, {DAILY: projected})

    teleport_file = output / 'ws_quest_teleports.txt'
    teleport_bytes, count = re.subn(
        rb'(?m)(?<=^# ServerQuestSha256=)' + staged_info['sha256'].encode('ascii'),
        sha(quest_bytes).encode('ascii'), (daily_stage / teleport_file.name).read_bytes())
    if count != 1:
        raise ValueError('Teleport metadata does not match the daily stage')
    teleport_file.write_bytes(teleport_bytes)
    report = {
        'quest_objectives': QUEST_GROUPS,
        'added_daily': DAILY,
        'updated_npc_members': npc_changes,
        'spawn_maps': {template: sorted(active[template]) for template in npc_changes},
        'preserved_daily_stage': sorted(FOLLOWUP_QUESTS),
        'sha256': {p.name: sha(p.read_bytes()) for p in (npc_file, quest_file, teleport_file)},
    }
    (output / 'quest-groups-manifest.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(report))


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    for flag in ('common', 'client-quests', 'client-npcs', 'daily-stage', 'source', 'output'):
        parser.add_argument('--' + flag, type=Path, required=True)
    main(**vars(parser.parse_args()))
