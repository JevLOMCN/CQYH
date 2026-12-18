"""Map the exported swven quest table onto the current GS schema.

Keep native script and coordinate columns, and hold rows requiring an unknown
producer, save format, realm rule or reward semantics for manual implementation.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re
import struct
import sys

from audit_settings import decode, sha, table

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'WorldServiceFix'))
from audit_world_services import scn


QUEST_KEY = 'QuestTempID'
UNRESTRICTED_CLASSES = {'7', '8'}
VARIABLE_COLUMNS = re.compile(r'(?:VarLimit|CheckVar)\.CheckVarType\d+')
NUMBER = re.compile(r'-?\d+')
ID = re.compile(r'[1-9]\d*')
NPC_TAG = re.compile(r'<#(?:N|NPC):\s*(\d+),\s*(\d+)\s*>', re.I)
KEEP_NATIVE = {
    'BeforeAcceptScriptName', 'AfterAcceptScriptName', 'BeforeCompleteScriptName',
    'AfterCompleteScriptName', 'AbandonScriptName', 'StartZone', 'PackageFolder',
}
CONDITION_FIELDS = (
    'QuestType', 'ResetType', 'StartType', 'FinishType', 'StartNPCNew', 'StartNPCMap',
    'FinishNpcNew', 'StartItem', 'FinishItem', 'PreQuestTempID1', 'PreQuestTempID2',
    'MinLevelLimit', 'MaxLevelLimit', 'ClassLimit', 'TalkNpcID', 'TalkNpcMap',
    'TalkVarID', 'ExplorVarID', 'AutoStartNextID', 'MaxCompleteCount',
)
CALLBACK_FIELDS = tuple(x for x in KEEP_NATIVE if x.endswith('ScriptName'))
TEXT_FIELDS = {'QuestName', 'AcceptQuestDesc', 'QuestDescript', 'QuestCompletedDescript',
               'AcceptQuestDialog', 'PreSubmitQuestDialog', 'CompleteQuestDialog'}


def integer(row, key, default=0):
    value = row.get(key, '')
    if not value:
        return default
    if not NUMBER.fullmatch(value):
        raise ValueError(f'{key}={value!r} is not a native scalar')
    number = int(value)
    if not -2**31 <= number < 2**31:
        raise ValueError(f'{key} outside signed native range')
    return number


def keyed(path, client, key):
    parsed = table(path, client)
    rows = {}
    for values in parsed['rows']:
        row = dict(zip(parsed['headers'], values))
        key_value = row[key]
        if not ID.fullmatch(key_value):
            continue
        number = int(key_value)
        if number in rows:
            raise ValueError(f'{path.name} repeats {key} {number}')
        rows[number] = row
    return parsed, rows


def supported_ids(path, key):
    parsed = table(path)
    index = parsed['headers'].index(key)
    return {int(row[index]) for row in parsed['rows'] if ID.fullmatch(row[index])}


def item_catalog(directory):
    items = {}
    for name in ('item.txt', 'item_armor.txt'):
        parsed = table(directory / name)
        for values in parsed['rows']:
            row = dict(zip(parsed['headers'], values))
            if ID.fullmatch(row['ID']):
                items[int(row['ID'])] = row
    return items


def range_of(qid):
    if 0 < qid < 2048:
        return 'normal'
    if 2048 <= qid < 3072:
        return 'emergency'
    if 4096 <= qid < 5120:
        return 'circle'
    if 5120 <= qid < 6144:
        return 'bounty'
    if 10_000_000 <= qid < 10_000_256:
        return 'repeat-native'
    if 10_000_256 <= qid < 10_000_512:
        return 'repeat-extended'
    return 'unhandled'


def overlay_file(runtime, overlays, relative):
    return next((root / relative for root in reversed(overlays) if (root / relative).is_file()), runtime / relative)


def spawn_maps(runtime, overlays):
    scene_table = table(runtime / 'setting/scene.txt')
    ix_scene = scene_table['headers'].index('SceneID')
    ix_name = scene_table['headers'].index('ConfigName')
    scenes = {(int(line[ix_scene]), line[ix_name]) for line in scene_table['rows']
              if ID.fullmatch(line[ix_scene]) and line[ix_name]}
    active = defaultdict(set)
    for scene_id, name in scenes:
        config = Path('scene') / name / (name + '.scn')
        path = overlay_file(runtime, overlays, config)
        if not path.is_file():
            continue
        with path.open('rb') as f:
            prefix = f.read(8)
        if len(prefix) != 8 or struct.unpack('<II', prefix) != (0x7363656e, 12):
            continue
        for point in scn(path):
            if point['auto'] == 1:
                for template in point['templates']:
                    active[template].add(scene_id)
    scheduled = overlay_file(runtime, overlays, Path('script/activity/spawn_npc.lua'))
    for match in re.finditer(r'\bclosed\s*=\s*false,\s*npc\s*=\s*\{\s*(\d+)\s*\}[^\n]*\n(.*?)(?=\n\}\},)',
                             decode(scheduled.read_bytes())[0], re.S):
        for scene_id in re.findall(r'\{\s*scene\s*=\s*(\d+)\s*,', match[2]):
            active[int(match[1])].add(int(scene_id))
    return active, {scene_id for scene_id, _ in scenes}


def reference_errors(q, refs, quest_ids):
    failures = []
    native_npcs, native_groups, group_maps, active, scenes, items, doodads, buffs, titles = refs
    for fld, map_fld in [('StartNPCNew', 'StartNPCMap'), ('TalkNpcID', 'TalkNpcMap'), ('FinishNpcNew', None)]:
        npc = integer(q, fld)
        if not npc:
            continue
        map_id = integer(q, map_fld) if map_fld else 0
        if fld == 'FinishNpcNew':
            known = {int(map_) for source in ('QuestCompletedDescript', 'CompleteQuestDialog')
                     for actor, map_ in NPC_TAG.findall(q.get(source, '')) if int(actor) == npc}
        else:
            known = {map_id} if map_id else set()
        if npc not in native_npcs or not active[npc] or (known and not (active[npc] & known)):
            failures.append(f'{fld}:{npc}@{sorted(known)} unavailable in enabled scene records')
    for fld, val in q.items():
        if not val or not NUMBER.fullmatch(val) or int(val) <= 0:
            continue
        value = int(val)
        if re.search(r'(?:CheckItemID|AwardItemID)\d+$', fld) or fld in {'StartItemID', 'FinishItemID'}:
            if value not in items:
                failures.append(f'{fld}: item {value} absent from native tables')
            elif re.search(r'AwardItemID\d+$', fld):
                quantity = integer(q, fld.replace('AwardItemID', 'AwardItemCnt'))
                capacity = integer(items[value], 'Dur') if items[value].get('DurType') == 'DURTYPE_STACK' else 1
                if not 1 <= quantity <= capacity:
                    failures.append(f'{fld}: reward count {quantity} cannot be created as one native record of item {value}')
        elif re.search(r'CheckKillNpcNew\d+$', fld):
            scene = integer(q, fld.replace('CheckKillNpcNew', 'CheckKillNpcMap'))
            if value not in native_npcs or (scene and scene not in active[value]):
                failures.append(f'{fld}: NPC template {value} has no active spawn on map {scene}')
        elif re.search(r'CheckKillNpcGroupId\d+$', fld):
            scene = integer(q, fld.replace('CheckKillNpcGroupId', 'CheckKillNpcMap'))
            if value not in native_groups or (scene and scene not in group_maps[value]):
                failures.append(f'{fld}: NPC group {value} has no active spawn on map {scene}')
        elif re.search(r'CheckKillDoodadID\d+$', fld) and value not in doodads:
            failures.append(f'{fld}: doodad template {value} absent')
        elif re.search(r'(?:(?:CheckKillNpcMap|CheckItemMap|DestMapId)\d+|TalkNpcMap|StartNPCMap)$', fld) and value not in scenes:
            failures.append(f'{fld}: map {value} absent')
        elif fld in {'PreQuestTempID1', 'PreQuestTempID2', 'AutoStartNextID'} and value not in quest_ids:
            failures.append(f'{fld}: quest {value} unavailable')
        elif fld in {'AwardBuff', 'OfferBuff', 'CheckBuff', 'BuffLimit'} and value not in buffs:
            failures.append(f'{fld}: aura {value} absent')
        elif fld == 'AwardTitle' and value not in titles:
            failures.append(f'{fld}: title {value} absent')
    return failures


def native_scalar_columns(source):
    text = source.read_text(encoding='utf-8')
    # Dynamic homogeneous columns use a literal prefix and append an index.
    fixed = set(re.findall(r'READ_(?:INT|LENGTH)\("([^"]+)"', text))
    prefixes = {'ItemLimit.CheckItemID', 'ItemLimit.CheckItemCnt'}
    prefixes.update(re.findall(r'"([\w.]+)%d"', text))
    return lambda col: col in fixed or any(re.fullmatch(re.escape(p) + r'\d+', col) for p in prefixes)


def unsupported(q, qid, native):
    reasons = []
    if native and q['Index'] != native['Index']:
        return ['same ID has a different content key; requires explicit saved-progress migration']
    storage = range_of(qid)
    if native is None and storage not in {'normal', 'repeat-native'}:
        reasons.append(f'{storage}: absent wired generator or native save capacity')
    if not native:
        if any(integer(q, f) for f in ('CheckVersion', 'HideInVersion', 'CloseVersion')):
            reasons.append('realm-specific visibility has no verified native policy')
        if integer(q, 'IsRemoteServerQuest'):
            reasons.append('remote-server quest requires activity host')
        if integer(q, 'QuestType') > 11:
            reasons.append('new quest category requires its native event producer')
        if (integer(q, 'StartType') != 0 or not integer(q, 'StartNPCNew')):
            reasons.append('missing NPC acceptance; implicit activity or item entry requires explicit server trigger')
        if integer(q, 'FinishType') not in (0, 3) or (integer(q, 'FinishType') == 0 and not integer(q, 'FinishNpcNew')):
            reasons.append('completion route requires an area or another native handler')
        if integer(q, 'FinishType') == 3 and not any(
            integer(q, col) > 0 for col in q
            if re.search(r'(?:CheckKillNpcCnt|CheckKillDoodadCnt|CheckItemCnt|CheckKillPlayerCnt)\d+$', col) and not col.startswith('OfferItem.')
        ):
            reasons.append('automatic completion lacks a supported observable objective')
    if integer(q, 'ExplorVarID', -1) >= 0 and (not native or integer(q, 'ExplorVarID', -1) != integer(native, 'ExplorVarID', -1)):
        reasons.append('new area variable requires a matching server trigger')
    if any(x and x != '0' for k, x in q.items() if re.search(r'(?:AwardItemBinded|CheckItemBinded)\d+$', k)):
        reasons.append('item binding differs from native quest schema')
    if any(x and x != '0' for k, x in q.items() if k.startswith('RecycleItem.RecycleItemID')):
        reasons.append('recycle objective requires separate item-consumption handler')
    if any(x not in ('', '0', '-1', 'vtInvalid') for k, x in q.items() if re.fullmatch(r'CheckVar\.CheckVar(?:Type|ID|Cnt)([5-9]|10)', k)):
        reasons.append('completion uses variable slots above native capacity')
    if any(integer(q, x) for x in ('CheckClassVar.CheckClassVarCnt6', 'CheckClassVar.CheckClassVarCnt7')):
        reasons.append('per-class objective requires add-on production')
    if any(integer(q, x) > 255 for x in q if re.search(r'(?:CheckKillNpcCnt|CheckKillDoodadCnt)\d+$', x)):
        reasons.append('objective count above native serialized 8-bit capacity')
    if storage == 'normal' and integer(q, 'MaxCompleteCount') != 1:
        reasons.append('normal quest completion cannot use a repeat counter')
    if storage == 'repeat-native' and not 1 <= integer(q, 'MaxCompleteCount') < 255:
        reasons.append('repeat quest maximum outside native counter range')
    if storage == 'repeat-native' and integer(q, 'ResetType') not in (0, 1, 2):
        reasons.append('repeat reset type is not recognized')
    if not native and any(integer(q, k) for k in ['AwardCurrencyAmount', 'AwardCurrencyAmountEx']) and any(
        integer(q, k) < 0 or integer(q, k) > 0x7fffffff for k in ['AwardCurrencyAmount', 'AwardCurrencyAmountEx']
    ):
        reasons.append('currency amount requires a validated payout or debit route')
    return reasons


def staged_row(client, native, header, source_scalars):
    dest = {col: native[col] if native else '' for col in header}
    for col in header:
        if col in KEEP_NATIVE or col.startswith('Destinations.'):
            if not native:
                dest[col] = '0' if col == 'StartZone' or col.startswith('Destinations.') else ''
            continue
        copy = {'StartItem': 'StartItemID', 'FinishItem': 'FinishItemID'}.get(col, col)
        if copy not in client:
            continue
        value = client[copy]
        if col == 'ClassLimit' and value in UNRESTRICTED_CLASSES and native and native[col] in UNRESTRICTED_CLASSES:
            continue
        if source_scalars(col):
            integer(client, copy)
        if VARIABLE_COLUMNS.fullmatch(col) and not re.fullmatch(r'vt(?:Invalid|Role|Quest|Scene|Global)', value):
            raise ValueError(f'unrecognized native variable namespace {col}={value!r}')
        if '\t' in value or '\r' in value or '\n' in value or '\x00' in value:
            if col in TEXT_FIELDS:
                value = ' '.join(value.split())
            else:
                raise ValueError(f'{col} includes a native delimiter')
        dest[col] = value
    return dest


def run(client_path, runtime, overlays, item_overlay, source, output):
    c_parsed, clients = keyed(client_path, True, QUEST_KEY)
    server_path = runtime / 'setting/quest.txt'
    s_parsed, native_rows = keyed(server_path, False, QUEST_KEY)
    if c_parsed['badRows'] or s_parsed['badRows']:
        raise ValueError('Input quest tables have malformed row widths')
    settings = runtime / 'setting'
    active, scenes = spawn_maps(runtime, overlays)
    npc_path = overlay_file(runtime, overlays, Path('setting/npc.txt'))
    npc_table = table(npc_path)
    ix_template, ix_group = (npc_table['headers'].index(col) for col in ('TemplateID', 'GroupID'))
    npcs = {int(row[ix_template]) for row in npc_table['rows'] if ID.fullmatch(row[ix_template])}
    group_maps = defaultdict(set)
    for row in npc_table['rows']:
        if ID.fullmatch(row[ix_template]) and ID.fullmatch(row[ix_group]):
            group_maps[int(row[ix_group])].update(active.get(int(row[ix_template]), ()))
    groups = set(group_maps)
    items = item_catalog(item_overlay or settings)
    doodads = supported_ids(settings / 'doodad.txt', 'ID')
    buffs = supported_ids(settings / 'aura.txt', 'TemplateID')
    titles = supported_ids(settings / 'title.txt', 'ID')
    references = npcs, groups, group_maps, active, scenes, items, doodads, buffs, titles
    header = s_parsed['headers']
    scalar = native_scalar_columns(source)
    staged = {}
    audit = {}

    for qid, q in sorted(clients.items()):
        native = native_rows.get(qid)
        reasons = unsupported(q, qid, native)
        refs = reference_errors(q, references, clients.keys() | native_rows.keys())
        reasons += refs
        record = {'id': qid, 'key': q['Index'], 'name': q['QuestName'], 'range': range_of(qid),
                  'status': 'existing-retained' if native else 'missing',
                  'constraints': {k: q.get(k) for k in CONDITION_FIELDS if q.get(k) not in ('', '0', None)},
                  'objective': {k: v for k, v in q.items() if k.startswith(('CheckKillNpc.', 'CheckKillDoodad.', 'CheckItem.', 'CheckVar.')) and v not in ('', '0', '-1', 'vtInvalid')},
                  'reward': {k: v for k, v in q.items() if k.startswith(('Award', 'Selectable')) and v not in ('', '0', '-1')},
                  'reasons': reasons}
        audit[qid] = record
        if reasons:
            continue
        try:
            dest = staged_row(q, native, header, scalar)
        except ValueError as e:
            reasons.append(str(e))
            continue
        if native:
            changes = {k: [native[k], dest[k]] for k in header if native[k] != dest[k]}
            if not changes:
                record['status'] = 'already-matched'
                continue
            if any(native[k] for k in CALLBACK_FIELDS) or qid in {1047, 1089, 2039, 2040, 2047} or 1420 <= qid <= 1460:
                reasons.append('existing callback or locally calibrated special quest; whole row retained')
                continue
            if any(k in changes for k in ('QuestType', 'ResetType', 'StartType', 'FinishType')):
                reasons.append('same-ID workflow changes need active-quest migration')
                continue
            if range_of(qid) in ('circle', 'bounty', 'emergency'):
                reasons.append('generator and referenced subtable must be migrated with this row')
                continue
            record['changed'] = changes
        staged[qid] = dest

    # A high-level entry is not ready if its predecessor or automatic successor
    # would still be rejected. Remove the whole dependent set, not just a leaf.
    conflicts = {qid for qid, rec in audit.items() if clients[qid]['Index'] != native_rows.get(qid, clients[qid])['Index']}
    while True:
        allowed = (native_rows.keys() | staged.keys()) - conflicts
        dangling = {qid: [integer(row, fld) for fld in ('PreQuestTempID1', 'PreQuestTempID2', 'AutoStartNextID')
                         if integer(row, fld) and integer(row, fld) not in allowed]
                    for qid, row in staged.items()}
        dangling = {qid: ids for qid, ids in dangling.items() if ids}
        if not dangling:
            break
        for qid, ids in dangling.items():
            del staged[qid]
            audit[qid]['reasons'].append(f'prerequisite or next quest not mapped: {ids}')

    text, encoding = decode(server_path.read_bytes())
    lines = text.splitlines()
    id_index = header.index(QUEST_KEY)
    for index, line in enumerate(lines[1:], 1):
        values = line.split('\t')
        if len(values) == len(header) and ID.fullmatch(values[id_index]) and int(values[id_index]) in staged:
            lines[index] = '\t'.join(staged[int(values[id_index])][col] for col in header)
    for qid, row in sorted(staged.items()):
        audit[qid]['status'] = 'updated' if qid in native_rows else 'added'
        if qid not in native_rows:
            lines.append('\t'.join(row[col] for col in header))
    output.mkdir(parents=True, exist_ok=True)
    stage = output / 'quest.txt'
    newline = '\r\n' if '\r\n' in text else '\n'
    stage.write_bytes((newline.join(lines) + newline).encode(encoding))
    parsed, accepted = keyed(stage, False, QUEST_KEY)
    if len(accepted) != len(native_rows.keys() | staged.keys()) or parsed['badRows']:
        raise ValueError('Candidate native rows did not round-trip')
    for qid, row in native_rows.items():
        if qid not in staged and accepted[qid] != row:
            raise ValueError(f'Unselected native row {qid} was changed')
    summary = {'client_sha256': c_parsed['sha256'], 'server_sha256': s_parsed['sha256'],
               'candidate_sha256': sha(stage.read_bytes()), 'client_count': len(clients),
               'server_count': len(native_rows), 'candidate_count': len(accepted),
               'status': dict(Counter(rec['status'] for rec in audit.values())),
               'with_active_native_spawn_evidence': len(active), 'native_preserved_only': sorted(native_rows.keys() - clients.keys()),
               'item_source': str(item_overlay or settings),
               'requires_quest_core_patch': any(range_of(qid) == 'repeat-native' for qid in staged),
               'mode': 'isolated; static loader, references and data policy only'}
    (output / 'manifest.json').write_text(json.dumps({'summary': summary, 'quests': list(audit.values())}, ensure_ascii=False, indent=2), encoding='utf-8')
    print(json.dumps(summary, ensure_ascii=False))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--client', type=Path, required=True)
    parser.add_argument('--runtime', type=Path, required=True)
    parser.add_argument('--overlay', type=Path, action='append', default=[], help='World candidate, earlier to later precedence')
    parser.add_argument('--item-overlay', type=Path, help='Optional paired item/item_armor candidate settings directory')
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    run(args.client, args.runtime, args.overlay, args.item_overlay, args.source, args.output)
