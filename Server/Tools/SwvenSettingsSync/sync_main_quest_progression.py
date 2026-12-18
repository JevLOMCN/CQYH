"""Synchronize authored main objectives and route indices without replacing server scripts or reward bindings."""
import argparse, hashlib, json
from pathlib import Path

def table(file):
    lines = file.read_bytes().decode('utf-16').split('\n')
    header = lines[0].rstrip('\r').split('\t')
    result = {}
    for index, line in enumerate(lines[3:], 3):
        fields = line.rstrip('\r').split('\t')
        row = dict(zip(header, fields))
        key = row.get('QuestTempID', '')
        if key.isdigit() and int(key):
            if int(key) in result and result[int(key)][1] != row:
                raise ValueError(f'conflicting quest {key}')
            result[int(key)] = index, row
    return lines, header, result

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest().upper()

def generate(client, source, dest):
    if source.resolve() == dest.resolve():
        raise ValueError('Stage changes outside the running installation')
    dest.mkdir(parents=True, exist_ok=True)
    _, _, clients = table(client)
    lines, header, server = table(source/'quest.txt')
    main = {i: row for i, (_, row) in clients.items() if row['QuestType'] == '0'}
    assert main.keys() <= server.keys() and len(main) == 267
    sync = {'MinLevelLimit','CheckLevel','StartNPCMap','PreQuestTempID1','PreQuestTempID2',
            'AutoStartNextID','StartNPCNew','FinishNpcNew','FinishType','StartType','ClassLimit'}
    sync.update(k for k in header if k.startswith(('CheckKillNpc.CheckKillNpc', 'CheckItem.CheckItemNav', 'CheckItem.CheckItemMap')))
    # Role variable 865 has a native reputation equivalent in this version.
    # Keep native scripts, reward classes and reputation checks.
    changes = []
    for i in sorted(clients.keys() & server.keys()):
        n, row = server[i]
        c = clients[i][1]
        if i in main:
            assert row['QuestType'] == '0'
            for key in ('PreQuestTempID1','PreQuestTempID2'):
                assert int(c[key] or 0) in ({0} | server.keys())
            fields = sync & c.keys()
        else:
            stem = 'CheckKillNpc.CheckKillNpc'
            ids = [stem+k+str(j) for k in ('New','GroupId') for j in range(1,5)]
            if any(row[k]!=c[k] for k in ids):
                continue
            fields = {stem+'Cnt'+str(j) for j in range(1,5)}
            if any(not (0 < int(c[k] or 0) < int(row[k] or 0)) or
                   not any(int(row[stem+f+k[-1]] or 0) for f in ('New','GroupId'))
                   for k in fields if c[k]!=row[k]):
                continue
        parts=lines[n].split('\t')
        for key in sorted(fields):
            if row[key]==c[key]:
                continue
            assert parts[header.index(key)] == row[key]
            parts[header.index(key)]=c[key]
            changes.append([i,key,row[key],c[key]])
        lines[n]='\t'.join(parts)
    (dest/'quest.txt').write_bytes('\n'.join(lines).encode('utf-16'))
    old,new=sha(source/'quest.txt'),sha(dest/'quest.txt')
    # Explicit stage replacements use client completion tags, and the scene of
    # 6693 (the guide replacing the old 6692 hand-in on the same map).
    turn={1450:(6686,142),1502:(7119,143),1514:(7119,143),1564:(6761,146),1667:(6693,143),1808:(6796,147)}
    for i,(npc,scene) in turn.items():
        assert int(main[i]['FinishNpcNew'])==npc
        assert i==1667 or f'<#N:{npc},{scene}>' in main[i]['QuestCompletedDescript']
    for kind in ('locations','navigation','teleports'):
        filename=f'ws_quest_{kind}.txt'
        text=(source/filename).read_bytes().decode('ascii')
        assert text.count(old)==1
        output=[]
        for line in text.replace(old,new).splitlines():
            if not line or line.startswith('#'):
                output.append(line)
                continue
            a=list(map(int,line.split()))
            i=a[0]
            if kind=='locations' and i in main:
                a[-1]=int(main[i]['AutoStartNextID'] or 0)
            if kind=='navigation' and (i,a[1],a[2]) in ((1455,1,1),(1514,1,0)):
                continue
            if i in turn:
                npc,scene=turn[i]
                if kind=='teleports':
                    a[3:]=[npc,scene]
                elif kind=='locations' and i!=1450:
                    a[3:11]=[npc,scene,0,0,0,5,1,0]
                elif kind=='navigation' and (i!=1450 or a[1]==9):
                    a[5:]=[npc,scene,0,0,0]
                    if i in (1514,1564) and a[1]==0:
                        output.append(' '.join(map(str,a)))
                        a[1]=9
            output.append(' '.join(map(str,a)))
        (dest/filename).write_bytes(('\n'.join(output)+'\n').encode('ascii'))
    print('main quests',len(main),'fields changed',len(changes),'quests changed',len(set(x[0] for x in changes)),new)
    (dest.parent/'quest-diff.json').write_text(json.dumps(changes,ensure_ascii=False,indent=1),encoding='utf8')

if __name__=='__main__':
    p=argparse.ArgumentParser()
    for arg in ('client','source','dest'):
        p.add_argument(arg,type=Path)
    a=p.parse_args()
    generate(a.client,a.source,a.dest)

