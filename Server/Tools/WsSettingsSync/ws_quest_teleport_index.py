"""Build/validate WS quest teleport metadata; never deploy or mutate quest tables.

Validation only hashes input bytes and checks ASCII metadata. It does not load
decryption keys, parse game tables, or change task/inventory state.
"""
from __future__ import annotations
import argparse
import csv
import hashlib
import io
import json
import re
from pathlib import Path

MAGIC = '# WS_QUEST_TELEPORT_V1'
MAX_INT = 2147483647

def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest().upper()

def decode(raw):
    if raw.startswith((b'\xff\xfe', b'\xfe\xff')):
        return raw.decode('utf-16')
    if raw.startswith(b'\xef\xbb\xbf'):
        return raw.decode('utf-8-sig')
    for encoding in ('utf-8', 'gb18030'):
        try:
            text = raw.decode(encoding)
            if '\x00' not in text:
                return text
        except UnicodeError:
            pass
    raise ValueError('Unrecognized quest text encoding')

def read_client(raw, keys):
    try:
        text = decode(raw)
        if text.startswith('Index\t') or text.startswith('QuestTempID\t'):
            return text
    except (ValueError, UnicodeError):
        pass
    blob = Path(keys).read_bytes()
    if len(blob) != 65536:
        raise ValueError('WS positional tables must contain 65536 bytes')
    output = bytearray(len(raw))
    for offset in range(256):
        table = blob[offset*256:(offset+1)*256]
        if len(set(table)) != 256:
            raise ValueError('Invalid WS positional permutation')
        output[offset::256] = raw[offset::256].translate(table)
    return decode(bytes(output))

def table(text):
    reader = csv.DictReader(io.StringIO(text), delimiter='\t')
    if not reader.fieldnames or 'QuestTempID' not in reader.fieldnames:
        raise ValueError('Missing QuestTempID column')
    rows, conflicts = {}, set()
    for row in reader:
        value = row.get('QuestTempID', '')
        if not value or not value.isascii() or not value.isdecimal():
            continue  # Scope/description rows are not quest records.
        identifier = int(value)
        if identifier <= 0 or identifier > MAX_INT:
            raise ValueError('Quest ID is outside int32 range')
        if identifier in rows and rows[identifier] != row:
            conflicts.add(identifier)
        else:
            rows[identifier] = row
    for identifier in conflicts:
        rows.pop(identifier, None)
    return rows, conflicts

def number(row, field):
    value = (row.get(field) or '0').strip()
    if not re.fullmatch(r'-?[0-9]+', value, flags=re.ASCII):
        raise ValueError('Invalid integer in '+field)
    parsed = int(value)
    if not -MAX_INT-1 <= parsed <= MAX_INT:
        raise ValueError('Integer outside int32 in '+field)
    return parsed

NPC_TAG = r'<#NA?:\s*([0-9]+)\s*,\s*([0-9]+)\s*>'
DESCRIPTIONS = ('QuestDescript', 'AcceptQuestDesc', 'QuestCompletedDescript')

def kill_target(row):
    suffixes = sorted({int(match[1]) for key in row if (match := re.fullmatch(r'CheckKillNpc\.CheckKillNpcNew([0-9]+)', key))})
    for suffix in suffixes:
        npc = number(row, 'CheckKillNpc.CheckKillNpcNew'+str(suffix))
        if npc > 0:
            return npc, max(0, number(row, 'CheckKillNpc.CheckKillNpcMap'+str(suffix)))
    return None

def travel_target(row, rows):
    # Area-completion quests have no NPC of their own; the destination is the
    # NPC named in the description or the next chained quest's first actor,
    # restricted to the map of the description's navigation link.
    text = ''.join(row.get(field) or '' for field in DESCRIPTIONS)
    maps = {int(value) for value in re.findall(r'<#Nav:[^,>]*,\s*([0-9]+)\s*>', text)}
    candidates = [(int(npc), int(map_id)) for npc, map_id in re.findall(NPC_TAG, text)]
    following = rows.get(number(row, 'AutoStartNextID'))
    if following:
        start, start_map = number(following, 'StartNPCNew'), number(following, 'StartNPCMap')
        if start > 0 and start_map > 0:
            candidates.append((start, start_map))
        if (kill := kill_target(following)) and kill[1] > 0:
            candidates.append(kill)
        finish = number(following, 'FinishNpcNew')
        following_text = ''.join(following.get(field) or '' for field in DESCRIPTIONS)
        candidates += [(finish, int(map_id)) for npc, map_id in re.findall(NPC_TAG, following_text) if int(npc) == finish > 0]
    for npc, map_id in candidates:
        if 0 < npc <= MAX_INT and 0 < map_id <= MAX_INT and (not maps or map_id in maps):
            return npc, map_id
    return None

def target(row, rows=None, can=0):
    finish, start, start_map = (number(row, field) for field in ('FinishNpcNew', 'StartNPCNew', 'StartNPCMap'))
    # QuestTeleportCan 1 is offered while objectives are in progress, so it
    # leads to the objective rather than the hand-in NPC.
    if can == 1 and (kill := kill_target(row)):
        return kill
    if finish > 0:
        # Match this NPC rather than borrowing an unrelated map from prose.
        priority = ['QuestCompletedDescript', 'QuestDescript', 'PreSubmitQuestDialog', 'CompleteQuestDialog']
        fields = priority + [key for key in row if key not in priority]
        for field in fields:
            for npc, map_id in re.findall(r'<#NA?:\s*([0-9]+)\s*,\s*([0-9]+)\s*>', row.get(field) or ''):
                if int(npc) == finish and 0 < int(map_id) <= MAX_INT:
                    return finish, int(map_id)
        if finish == start and start_map > 0:
            return finish, start_map
        return finish, 0
    if kill := kill_target(row):
        return kill
    if travel := travel_target(row, rows or {}):
        return travel
    return (start, max(0, start_map)) if start > 0 else (0, 0)

def records(client_rows, server_rows, conflicts=()):
    output, blocked = [], [{'quest': value, 'reason': 'conflicting duplicate quest rows'} for value in sorted(conflicts)]
    for identifier, row in sorted(client_rows.items()):
        if identifier not in server_rows:
            continue
        try:
            can, cost, count = (number(row, field) for field in ('QuestTeleportCan', 'QuestTeleportCostID', 'QuestTeleportCostCnt'))
            if can <= 0 and cost <= 0:
                continue
            if cost < 0 or (cost > 0 and not 1 <= count <= 32767) or (cost == 0 and count != 0):
                raise ValueError('Invalid teleport item/count; free teleports require count0')
            npc, map_id = target(row, client_rows, can)
            if npc <= 0:
                raise ValueError('No target NPC')
            output.append((identifier, cost, count, npc, map_id))
        except ValueError as error:
            blocked.append({'quest': identifier, 'reason': str(error)})
    return output, blocked

def build(client_quest, server_quest, metadata, keys, report=None):
    client_quest, server_quest, metadata = map(Path, (client_quest, server_quest, metadata))
    if metadata.resolve() in (client_quest.resolve(), server_quest.resolve()):
        raise ValueError('Metadata output must not replace an input quest table')
    clients, client_conflicts = table(read_client(client_quest.read_bytes(), keys))
    servers, server_conflicts = table(decode(server_quest.read_bytes()))
    rows, blocked = records(clients, servers, client_conflicts | server_conflicts)
    comments = [MAGIC, '# ClientQuestSha256='+sha(client_quest), '# ServerQuestSha256='+sha(server_quest)]
    text = '\n'.join(comments + [' '.join(map(str, row)) for row in rows])+'\n'
    metadata.parent.mkdir(parents=True, exist_ok=True)
    metadata.write_text(text, encoding='ascii', newline='')
    result = {'rows': len(rows), 'blocked': blocked, 'client_quests': len(clients), 'server_quests': len(servers),
              'client_quest_sha256': sha(client_quest), 'server_quest_sha256': sha(server_quest), 'deployed': False}
    validate(client_quest, server_quest, metadata)
    if report:
        Path(report).write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding='utf-8')
    return result

def validate(client_quest, server_quest, metadata):
    lines = Path(metadata).read_text(encoding='ascii').splitlines()
    if not lines or lines[0] != MAGIC:
        raise ValueError('Invalid WS quest teleport metadata version')
    required = {'ClientQuestSha256': sha(client_quest), 'ServerQuestSha256': sha(server_quest)}
    found, seen = {}, set()
    for line in lines[1:]:
        if line.startswith('# '):
            match = re.fullmatch(r'# (ClientQuestSha256|ServerQuestSha256)=([0-9A-Fa-f]{64})', line)
            if not match or match[1] in found:
                raise ValueError('Invalid or duplicate provenance comment')
            found[match[1]] = match[2].upper()
            continue
        if not re.fullmatch(r'[0-9]+(?: [0-9]+){4}', line, flags=re.ASCII):
            raise ValueError('Teleport row must contain exactly five ASCII integers')
        quest, cost, count, npc, map_id = map(int, line.split(' '))
        if not (0 < quest <= MAX_INT and 0 <= cost <= MAX_INT and 0 < npc <= MAX_INT and 0 <= map_id <= MAX_INT):
            raise ValueError('Teleport row integer out of range')
        if quest in seen or (cost > 0 and not 1 <= count <= 32767) or (cost == 0 and count != 0):
            raise ValueError('Duplicate quest or invalid teleport cost/count')
        seen.add(quest)
    if found != required:
        raise ValueError('Quest teleport metadata is stale: regenerate for current client/server quest tables')
    return {'rows': len(seen), 'valid': True}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('build', 'validate'))
    parser.add_argument('--client-quest', required=True)
    parser.add_argument('--server-quest', required=True)
    parser.add_argument('--metadata', required=True)
    parser.add_argument('--keys')
    parser.add_argument('--report')
    args = parser.parse_args()
    if args.action == 'build':
        if not args.keys:
            parser.error('build requires --keys; validate never loads keys')
        result = build(args.client_quest, args.server_quest, args.metadata, args.keys, args.report)
    else:
        result = validate(args.client_quest, args.server_quest, args.metadata)
    print(json.dumps(result, ensure_ascii=False))

if __name__ == '__main__':
    main()
