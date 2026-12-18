"""Stage verified bound rewards and compatible quests against the live quest table."""
from argparse import ArgumentParser
import json
from pathlib import Path
import re

from stage_quest_alignment import ID, QUEST_KEY, decode, integer, keyed, native_scalar_columns, sha, staged_row

REWARD = re.compile(r'(AwardItem\.AwardItem|SelectableAwardItem\.SelectableAwardItem)Binded(\d+)')
UNSUPPORTED = 'item binding differs from native quest schema'


def stage(client_path, native_path, audit_path, source, output):
    client, client_rows = keyed(client_path, True, QUEST_KEY)
    native, native_rows = keyed(native_path, False, QUEST_KEY)
    audit = json.loads(audit_path.read_text(encoding='utf-8-sig'))
    if audit['summary']['client_sha256'] != client['sha256'] or native['badRows']:
        raise ValueError('Unexpected client identity or malformed native quest table')

    header = native['headers']
    scalar = native_scalar_columns(source)
    audit_by_id = {entry['id']: entry for entry in audit['quests']}
    bindings, additions = [], {}
    for quest_id, row in client_rows.items():
        old = native_rows.get(quest_id)
        if old:
            if old['Index'] != row['Index']:
                continue
        elif audit_by_id[quest_id]['reasons'] != [UNSUPPORTED] or any(
            integer(row, field) and integer(row, field) not in native_rows
            for field in ('PreQuestTempID1', 'PreQuestTempID2', 'AutoStartNextID')
        ):
            continue

        # Collect only explicitly bound rewards with matching item and slot.
        # Client CheckItemBinded is a separate objective rule and cannot be
        # treated as a reward flag or ignored on a new quest.
        if not old and any(integer(row, col) for col in row if col.startswith('CheckItem.CheckItemBinded')):
            continue
        projected = old or staged_row(row, None, header, scalar)
        matches = []
        for field, value in row.items():
            match = REWARD.fullmatch(field)
            if not match or value != '1':
                continue
            prefix, slot = match[1], int(match[2]) - 1
            item_col = prefix + 'ID' + match[2]
            item = integer(row, item_col)
            if item > 0 and item == integer(projected, item_col):
                matches.append((quest_id, int(prefix.startswith('Selectable')), slot, item))
        if matches:
            bindings.extend(matches)
            if not old:
                additions[quest_id] = projected

    text, encoding = decode(native_path.read_bytes())
    newline = '\r\n' if '\r\n' in text else '\n'
    result = text if text.endswith(('\r', '\n')) else text + newline
    for row in additions.values():
        result += '\t'.join(row[col] for col in header) + newline
    output.mkdir(exist_ok=True, parents=True)
    quest = output / 'quest.txt'
    quest.write_bytes(result.encode(encoding))
    verified, final_rows = keyed(quest, False, QUEST_KEY)
    if verified['badRows'] or final_rows.keys() != native_rows.keys() | additions.keys():
        raise ValueError('Candidate quest rows did not round-trip')
    if any(final_rows[quest_id] != row for quest_id, row in native_rows.items()):
        raise ValueError('Existing quest rows changed')
    policy = output / 'ws_quest_reward_bindings.txt'
    lines = ['# quest ID, selectable (0/1), zero-based slot, required item ID']
    lines.extend('\t'.join(map(str, row)) for row in sorted(bindings))
    policy.write_text('\n'.join(lines) + '\n', encoding='ascii')
    evidence = {'base_sha': native['sha256'], 'new_sha': sha(quest.read_bytes()),
                'added_quests': list(additions), 'bound_reward_slots': len(bindings)}
    (output / 'manifest.json').write_text(json.dumps(evidence, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(evidence))


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    for name in ('client', 'native', 'audit', 'source', 'output'):
        parser.add_argument('--' + name, required=True, type=Path)
    args = parser.parse_args()
    stage(args.client, args.native, args.audit, args.source, args.output)
