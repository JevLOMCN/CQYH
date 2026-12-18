"""Add the reviewed, NPC-less Green daily quests to a native quest table."""
from argparse import ArgumentParser
import json
from pathlib import Path
import re

from stage_quest_alignment import (
    QUEST_KEY, decode, integer, keyed, native_scalar_columns, range_of, sha, staged_row,
)

# Client quest ID, required start map (0 means no restriction), and finish NPC.
DAILIES = {
    10000091: (0, 6606), 10000093: (0, 6606),
    10000121: (0, 6606), 10000122: (0, 6606), 10000123: (0, 6606),
    10000141: (102, 8237), 10000142: (124, 8237),
}
MISSING_START_NPC = 'missing NPC acceptance; implicit activity or item entry requires explicit server trigger'


def stage(common, clients, audit, source, output):
    native_path = common / 'setting/quest.txt'
    base_info, base = keyed(clients / 'quest.txt', True, QUEST_KEY)
    _, green = keyed(clients / 'quest_green.txt', True, QUEST_KEY)
    native_info, native = keyed(native_path, False, QUEST_KEY)
    report = json.loads(audit.read_text(encoding='utf-8-sig'))
    if (base_info['sha256'] != report['summary']['client_sha256']
            or native_info['sha256'] != report['summary']['server_sha256']
            or native_info['badRows']):
        raise ValueError('Daily quest audit is not for the current input tables')

    audited = {row['id']: row for row in report['quests']}
    fields = native_info['headers']
    scalars = native_scalar_columns(source)
    staged = {}
    for quest_id, (map_id, finish_npc) in DAILIES.items():
        row = base[quest_id]
        assessment = audited[quest_id]
        if (quest_id in native or row != green[quest_id] or assessment['reasons'] != [MISSING_START_NPC]
                or range_of(quest_id) != 'repeat-native'
                or integer(row, 'StartNPCNew') or integer(row, 'StartType') or integer(row, 'FinishType')
                or integer(row, 'StartNPCMap') != map_id or integer(row, 'FinishNpcNew') != finish_npc
                or integer(row, 'QuestType') != 5 or integer(row, 'ResetType') != 1
                or integer(row, 'MaxCompleteCount') != 1
                or 'Daily_' not in row['Index'] or integer(row, 'QuestTeleportCan') or integer(row, 'QuestTeleportCostID')
                or integer(row, 'PreQuestTempID1') not in native):
            raise ValueError(f'Unverified daily quest behavior: {quest_id}')
        projected = staged_row(row, None, fields, scalars)
        if any('"' in value for value in projected.values()):
            raise ValueError(f'Quest {quest_id} requires native quote review')
        staged[quest_id] = projected

    source_bytes = native_path.read_bytes()
    text, encoding = decode(source_bytes)
    newline = '\r\n' if '\r\n' in text else '\n'
    if not text.endswith(newline):
        raise ValueError('Unexpected native quest terminator')
    appended = ''.join('\t'.join(row[col] for col in fields) + newline for row in staged.values())
    result = (text + appended).encode(encoding)
    if not result.startswith(source_bytes):
        raise ValueError('Existing quest bytes changed')
    output.mkdir(parents=True, exist_ok=True)
    quest = output / 'quest.txt'
    quest.write_bytes(result)
    parsed, rows = keyed(quest, False, QUEST_KEY)
    if parsed['badRows'] or rows.keys() != native.keys() | staged.keys():
        raise ValueError('Native quest rows did not round-trip')

    metadata = (common / 'setting/ws_quest_teleports.txt').read_bytes()
    metadata, count = re.subn(rb'(?m)(?<=^# ServerQuestSha256=)' + native_info['sha256'].encode('ascii'),
                              sha(result).encode('ascii'), metadata)
    if count != 1:
        raise ValueError('Teleport metadata baseline does not match the active quest table')
    (output / 'ws_quest_teleports.txt').write_bytes(metadata)
    print(json.dumps({'added': list(staged), 'prior': len(native), 'new': len(rows),
                      'sha256': sha(result), 'required_map': DAILIES}))


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    for key in ('common', 'clients', 'audit', 'source', 'output'):
        parser.add_argument('--' + key, type=Path, required=True)
    args = parser.parse_args()
    stage(args.common, args.clients, args.audit, args.source, args.output)
