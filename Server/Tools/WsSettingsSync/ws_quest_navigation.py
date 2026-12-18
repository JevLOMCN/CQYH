"""Build state-specific quest routes from the shipped client navigation catalog.

Never uses acceptance text as an in-progress destination. Missing authoritative
objective locations are recorded, not replaced with the accepting NPC.
"""
import argparse
import json
import re
import csv
import io
import struct
from pathlib import Path
import ws_quest_teleport_index as q
from ws_quest_locations import Ground

MAGIC = '# WS_QUEST_NAVIGATION_V1'


def build(client, server, catalog, commonconfig, keys, output, preserve_legacy_veteran=True):
    clients, conflicts = q.table(q.read_client(Path(client).read_bytes(), keys))
    servers, server_conflicts = q.table(q.decode(Path(server).read_bytes()))
    data = json.loads(Path(catalog).read_text('utf8'))
    points = {(r['map'], r['name']): r['position'] for r in data['points']}
    ground = Ground(commonconfig)
    doodad_path = Path(client).with_name('quest_doodad.txt')
    doodads = {}
    if doodad_path.exists():
        for row in csv.DictReader(io.StringIO(q.read_client(doodad_path.read_bytes(), keys)), delimiter='\t'):
            if (row.get('QuestId') or '').isdigit():
                doodads[int(row['QuestId'])] = [int(v) >> 16 for k,v in row.items()
                    if k.startswith('Doodad') and v and v.isdigit() and int(v)>0]
    volumes = {}
    for v in data['volumes']:
        for quest in v['quests']:
            volumes.setdefault(quest, []).append(v)

    def collection_destination(quest, m):
        if m not in ground.scenes or not doodads.get(quest):
            return None
        name = ground.scenes[m]['ConfigName']
        raw = (ground.root/'scene'/name/(name+'.scn')).read_bytes()
        if struct.unpack_from('<I',raw,4)[0] != 12:
            raise ValueError('Unsupported SCN version')
        for i in range(struct.unpack_from('<i',raw,8)[0]):
            kind, size, offset = struct.unpack_from('<iii',raw,12+i*12)
            if kind != 3:
                continue
            end = offset+size
            groups = struct.unpack_from('<i',raw,offset)[0]
            at = offset+4
            for _ in range(groups):
                ids = [struct.unpack_from('<i',raw,at+20+j*8)[0] for j in range(8)]
                count = struct.unpack_from('<i',raw,at+84)[0]
                assert count>=0 and at+88+count*16<=end
                if set(ids)&set(doodads[quest]) and count:
                    # The native scene has already transformed these positions
                    # into fixed-point coordinates (1024 units per cm).
                    x,y,z = (round(n/1024) for n in struct.unpack_from('<iii',raw,at+88))
                    return (0,m,x,y,ground.height(m,x,y,z))
                at += 88+count*16
        return None
    npc_maps = {}
    for r in clients.values():
        n, m = q.number(r, 'StartNPCNew'), q.number(r, 'StartNPCMap')
        if n > 0 and m > 0:
            npc_maps.setdefault(n, set()).add(m)
        for field in ('QuestDescript', 'QuestCompletedDescript'):
            for n, m in re.findall(q.NPC_TAG, r.get(field) or ''):
                npc_maps.setdefault(int(n), set()).add(int(m))

    def npc_destination(npc, text):
        maps = {int(m) for n, m in re.findall(q.NPC_TAG, text) if int(n) == npc}
        if not maps:
            maps = npc_maps.get(npc, set())
        return (npc, next(iter(maps)), 0, 0, 0) if npc > 0 and len(maps) == 1 else None

    def nav_destination(m, name):
        if (m, name) not in points:
            return None
        ox, oy, oz = points[m, name]
        x, y = round(131072 + (ox-oy)*.7071), round((ox+oy)*.7071)
        return (0, m, x, y, ground.height(m, x, y, round(oz)))

    records, audit, missing, non_spatial = [], [], [], []
    for quest, r in sorted(clients.items()):
        if quest not in servers or quest in conflicts | server_conflicts:
            continue
        can, item, count = (q.number(r, f) for f in ('QuestTeleportCan', 'QuestTeleportCostID', 'QuestTeleportCostCnt'))
        if can <= 0 and item <= 0:
            continue
        if item < 0 or (item > 0 and not 1 <= count <= 32767) or (item == 0 and count):
            raise ValueError(f'Invalid cost/count: {quest}')
        routes = []

        def add(kind, index, dest, source):
            if dest is not None:
                row = (quest, kind, index, item, count, *dest)
                if row not in records:
                    records.append(row)
                    routes.append(dict(kind=kind, index=index, destination=dest, source=source))

        # Each actual objective has its own route; completed first objectives
        # no longer keep sending the player to an already cleared location.
        for prefix, kind, idfield, countfield in (
            ('CheckKillNpc', 1, 'CheckKillNpcNew', 'CheckKillNpcCnt'),
            ('CheckItem', 3, 'CheckItemID', 'CheckItemCnt'),
        ):
            for index in range(1, 5):
                if q.number(r, f'{prefix}.{countfield}{index}') <= 0:
                    continue
                m = q.number(r, f'{prefix}.{prefix}Map{index}')
                name = r.get(f'{prefix}.{prefix}Nav{index}') or ''
                try:
                    dest = nav_destination(m, name)
                except (ValueError, KeyError, FileNotFoundError) as error:
                    missing.append(dict(quest=quest, kind=kind, index=index-1, reason=str(error)))
                    dest = None
                if dest is None and kind == 1:
                    npc = q.number(r, f'{prefix}.{idfield}{index}')
                    if m <= 0:
                        named = [(len(v['MapDisplayName']), sid) for sid,v in ground.scenes.items()
                                 if v['MapDisplayName'] and v['MapDisplayName'] in (r.get('QuestDescript') or '')]
                        if named:
                            length=max(n for n,sid in named)
                            choices={sid for n,sid in named if n==length}
                            if len(choices)==1:
                                m=next(iter(choices))
                    dest = (npc,m,0,0,0) if npc>0 and m>0 else npc_destination(npc, r.get('QuestDescript') or '')
                if dest is None and kind == 3:
                    text = r.get(f'CheckItem.Description{index}') or ''
                    tags = re.findall(q.NPC_TAG,text)
                    if tags:
                        n, map_id = tags[-1]
                        dest=(int(n),int(map_id),0,0,0)
                    else:
                        try:
                            dest=collection_destination(quest,m)
                        except (ValueError,KeyError,FileNotFoundError) as error:
                            missing.append(dict(quest=quest,kind=kind,index=index-1,reason=str(error)))
                            dest=None
                add(kind, index-1, dest, f'{prefix}{index}')

        text = r.get('QuestDescript') or ''
        # Objective prose only. AcceptQuestDesc/QuestCompletedDescript often
        # contain the accepting/hand-in NPC and must not win this selection.
        default = None
        for name, m in re.findall(r'<#Nav:\s*([^,>]+),\s*(\d+)\s*>', text):
            try:
                default = nav_destination(int(m), name.strip())
            except (ValueError, KeyError, FileNotFoundError) as error:
                missing.append(dict(quest=quest, reason=str(error)))
            if default:
                break
        talk = q.number(r, 'TalkNpcID')
        if default is None and talk > 0:
            default = npc_destination(talk, text)
        # In a multi-hop sentence prefer the terminal actor, not an earlier
        # ferry/teleporter (e.g. 400:7119 -> 6602, 411:8230 -> 8232).
        if default is None:
            tags = re.findall(q.NPC_TAG, text)
            if tags:
                n, m = tags[-1]
                default = (int(n), int(m), 0, 0, 0)
        if default is None and volumes.get(quest) and len({v['map'] for v in volumes[quest]})==1:
            v=volumes[quest][0]
            ox,oy,oz=v['position']
            x,y=round(131072+(ox-oy)*.7071),round((ox+oy)*.7071)
            try:
                default=(0,v['map'],x,y,ground.height(v['map'],x,y,round(oz)))
            except (ValueError,KeyError,FileNotFoundError) as error:
                missing.append(dict(quest=quest,reason=str(error)))
        if preserve_legacy_veteran and quest==1564 and default:
            try:
                default=(0,146,117696,97216,ground.height(146,117696,97216,19088))
            except (ValueError,KeyError,FileNotFoundError) as error:
                missing.append(dict(quest=quest,reason=str(error)))
                default=None
        if default is None and routes:
            default=routes[0]['destination']
        add(0, 0, default, 'QuestDescript')
        finish = q.number(r, 'FinishNpcNew')
        add(9, 0, npc_destination(finish, r.get('QuestCompletedDescript') or ''), 'FinishNpcNew')
        if not any(x['kind'] != 9 for x in routes):
            non_spatial.append(dict(quest=quest, name=r.get('QuestName'),
                                    reason='hand-in only or local action; no invented objective location'))
        audit.append(dict(quest=quest, name=r.get('QuestName'), chapter=q.number(r, 'QuestChapter'), routes=routes))

    output = Path(output)
    comments = [MAGIC, '# ClientQuestSha256='+q.sha(client), '# ServerQuestSha256='+q.sha(server),
                '# NavigationCatalogSha256='+q.sha(catalog)]
    output.write_text('\n'.join(comments+[' '.join(map(str, r)) for r in records])+'\n', 'ascii')
    report = dict(quests=len(audit), routes=len(records), missing=missing, non_spatial=non_spatial, records=audit,
                  gui_verified=False, gameplay_tests_performed=False)
    Path(str(output)+'.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), 'utf8')
    return report


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('client', 'server', 'catalog', 'commonconfig', 'keys', 'output'):
        p.add_argument('--'+name, required=True)
    a = p.parse_args()
    result = build(**vars(a))
    print(json.dumps({k:v for k,v in result.items() if k != 'records'}, ensure_ascii=False))
