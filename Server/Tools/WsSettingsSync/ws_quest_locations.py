"""Stage authoritative WS quest destinations and arrival gates; no deployment.

Coordinates are old-world cm from GlobalMapsInfos NaviPointInfoList/quest
volumes, transformed to native cm. Runtime still projects onto walkable ground.
"""
from pathlib import Path
import argparse
import json
import re
import math
import struct
import ws_quest_teleport_index as legacy

MAGIC = '# WS_QUEST_LOCATIONS_V1'
TELEPORT, ARRIVAL = 1, 2

def pure_arrival(row):
    if legacy.number(row, 'QuestType') != 0 or any(legacy.number(row, f) > 0 for f in
            ('FinishNpcNew', 'FinishItem', 'TalkNpcID', 'CheckBuff', 'CheckLevel')):
        return False
    for key, value in row.items():
        if re.search(r'(CheckKillNpcCnt|CheckKillDoodadCnt|CheckItemCnt|CheckKillPlayerCount|CheckKillBufPlayerCount|SelectableAwardItemID)\d+$', key):
            if value and int(value) > 0:
                return False
    return True

def refs(row):
    seen = []
    for field in legacy.DESCRIPTIONS:
        for name, map_id in re.findall(r'<#Nav:\s*([^,>]+),\s*(\d+)\s*>', row.get(field) or ''):
            key = int(map_id), name.strip()
            if key not in seen:
                seen.append(key)
    return seen

class Ground:
    def __init__(self, commonconfig):
        self.root=Path(commonconfig)
        lines=legacy.decode((self.root/'setting/scene.txt').read_bytes()).splitlines()
        header=lines[0].split('\t')
        self.scenes={int(r[0]):dict(zip(header,r)) for line in lines[1:]
                     if (r:=line.split('\t'))[0].isdigit()}
        self.cache={}

    def meeting_point(self, scene, npc):
        # A quest-volume origin is not the NPC meeting point. Resolve the
        # explicit actor from this scene's real, enabled single-spawn record;
        # ambiguity is an error rather than a nearest-NPC guess.
        name=self.scenes[scene]['ConfigName']
        raw=(self.root/'scene'/name/(name+'.scn')).read_bytes()
        _,version,count=struct.unpack_from('<IIi',raw)
        if version!=12:raise ValueError('Unsupported meeting SCN version')
        points=[]
        for i in range(count):
            kind,size,at=struct.unpack_from('<iii',raw,12+i*12)
            if not 0<=at<=at+size<=len(raw):raise ValueError('Invalid meeting SCN block')
            if kind!=1:continue
            n=struct.unpack_from('<i',raw,at)[0]
            if size!=4+n*148:raise ValueError('Invalid meeting SCN stride')
            for j in range(n):
                off=at+4+j*148
                if struct.unpack_from('<i',raw,off)[0]==npc and struct.unpack_from('<i',raw,off+60)[0]==1:
                    points.append(tuple(round(x/1024) for x in struct.unpack_from('<iii',raw,off+16)))
        if len(points)!=1:raise ValueError('Meeting NPC must have one enabled spawn')
        return points[0]

    def zones(self, scene):
        if scene not in self.cache:
            name=self.scenes[scene]['ConfigName']
            raw=(self.root/'scene'/name/(name+'.phx')).read_bytes()
            _,version,_,_,count=struct.unpack_from('<IIiiI',raw)
            if version!=10:raise ValueError('Unsupported PHX version')
            at=20+256*32+256*4;zones={}
            for _ in range(count):
                zx,zy=struct.unpack_from('<HH',raw,at);n=struct.unpack_from('<i',raw,at+36)[0]
                zones[zx,zy]=(struct.unpack_from('<16H',raw,at+4),
                    [struct.unpack_from('<4I',raw,at+97+i*16) for i in range(n+1)])
                at+=97+(n+1)*16
            self.cache[scene]=zones
        return self.cache[scene]

    def height(self, scene, x, y, z):
        zones=self.zones(scene);candidates=[]
        for dx in range(-2,3):
            for dy in range(-2,3):
                xx=x//128+dx;yy=y//128+dy
                entry=zones.get((xx//4,yy//4))
                if not entry:continue
                indices,grids=entry;i=indices[(xx%4)*4+yy%4]
                if not 0<i<len(grids):continue
                seen=set()
                while i not in seen:
                    seen.add(i);n=grids[i][0]&127
                    if not 0<n<len(grids) or (z+128)//16 <= (grids[n][3]&4095):break
                    i=n
                a,b,c,d=grids[i]
                if not(d&(1<<28)) and not(a&(1<<23)) and not((a>>15)&3):
                    candidates.append((dx*dx+dy*dy,((d>>12)&4095)*16))
        if not candidates:raise ValueError('No walkable PHX ground within two grids')
        return min(candidates)[1]

def build(client, server, catalog, output, keys, commonconfig, preserve_legacy_veteran=True):
    clients, cc = legacy.table(legacy.read_client(Path(client).read_bytes(), keys))
    servers, sc = legacy.table(legacy.decode(Path(server).read_bytes()))
    data = json.loads(Path(catalog).read_text(encoding='utf8'))
    ground=Ground(commonconfig)
    points = {(p['map'], p['name']):p['position'] for p in data['points']}
    volumes = {}
    npc_maps={}
    for row in clients.values():
        npc,m=(legacy.number(row,f) for f in ('StartNPCNew','StartNPCMap'))
        if npc>0 and m>0:npc_maps.setdefault(npc,set()).add(m)
        for field in legacy.DESCRIPTIONS:
            for npc,m in re.findall(legacy.NPC_TAG,row.get(field) or ''):
                npc_maps.setdefault(int(npc),set()).add(int(m))
    for volume in data['volumes']:
        for quest in volume['quests']:
            volumes.setdefault(quest, []).append((volume['map'], volume['position']))
    results, audit, blocked = [], [], []
    for quest, row in sorted(clients.items()):
        if quest not in servers or quest in cc or quest in sc:
            continue
        can, cost, count = (legacy.number(row, f) for f in ('QuestTeleportCan', 'QuestTeleportCostID', 'QuestTeleportCostCnt'))
        enabled = can > 0 or cost > 0
        pure = pure_arrival(servers[quest])
        hints = refs(row)
        point = next(((m, points[(m,n)], n) for m,n in hints if (m,n) in points), None)
        # Collection/group-kill objectives often have no unique NPC: their
        # explicit map/Nav fields are the actual client guide destination.
        if can == 1:
            for key in row:
                if re.match(r'Check(?:KillNpc|Item)\..*Nav\d+$', key):
                    name = row[key]
                    mapkey = re.sub(r'Nav(\d+)$', r'Map\1', key)
                    m = legacy.number(row, mapkey)
                    if (m,name) in points:
                        point = (m, points[(m,name)], name)
                        break
        if not point and volumes.get(quest) and len({m for m,p in volumes[quest]}) == 1:
            m,p = volumes[quest][0]
            point = (m,p,'quest-volume')
        arrival = bool(point and (pure or legacy.number(servers[quest], 'ExplorVarID') >= 0))
        if not enabled and not arrival:
            continue
        if cost < 0 or (cost > 0 and not 1 <= count <= 32767) or (cost == 0 and count != 0):
            blocked.append(dict(quest=quest,reason='invalid cost/count'));continue
        npc, m = legacy.target(row, clients, can)
        # Never send an area quest back to its acceptance NPC. A named Nav
        # point wins for travel objectives and in-progress combat/collection.
        use_point = point and (arrival or can == 1 or npc <= 0 or hints)
        x=y=z=0
        if use_point:
            m, p, label = point
            ox,oy,oz = p
            x=round(131072+(ox-oy)*.7071);y=round((ox+oy)*.7071);z=round(oz)
            npc=0
            if preserve_legacy_veteran and quest == 1564: # Preserve the old client's accepted veteran location only.
                x,y,z=117696,97216,19088
            try:
                if quest == 1645 and pure:
                    # Current client explicitly guides to Xia Lao Da, map147.
                    # The old volume center is ~20 grids away; treating it as
                    # a five-grid circle rejects completion beside the NPC.
                    if not any((int(n),int(s))==(6793,147) for field in legacy.DESCRIPTIONS
                               for n,s in re.findall(legacy.NPC_TAG,row.get(field) or '')):
                        raise ValueError('Quest1645 meeting identity changed')
                    if m!=147:raise ValueError('Quest1645 meeting map changed')
                    x,y,z=ground.meeting_point(m,6793)
                    label='npc-meeting:6793'
                z=ground.height(m,x,y,z)
            except (ValueError,KeyError,FileNotFoundError) as error:
                blocked.append(dict(quest=quest,reason=str(error)));continue
        else:
            label='npc'
            if npc <= 0:
                blocked.append(dict(quest=quest,reason='no authoritative destination',hints=hints));continue
            if m==0:
                known=npc_maps.get(npc,set())
                if len(known)==1:m=next(iter(known))
                else:
                    text=row.get('QuestDescript') or ''
                    named=[(len(s['MapDisplayName']),i) for i,s in ground.scenes.items()
                           if s['MapDisplayName'] and s['MapDisplayName'] in text]
                    if named:
                        best=max(n for n,i in named);matches={i for n,i in named if n==best}
                        if len(matches)==1:m=next(iter(matches))
        flags=(TELEPORT if enabled else 0)|(ARRIVAL if arrival else 0)
        # Arrival and teleport share one point. NPC hand-in routes do not gain
        # an arrival gate merely because their prose mentions an area.
        if arrival and not use_point:
            flags &= ~ARRIVAL
        mode=2 if pure and (flags & ARRIVAL) else 1 if flags & ARRIVAL else 0
        result=(quest,cost,count,npc,m,x,y,z,5,flags,mode,legacy.number(row,'AutoStartNextID'))
        results.append(result)
        audit.append(dict(quest=quest,name=row.get('QuestName'),destination=label,route=list(result),hints=hints))
    comments=[MAGIC,'# ClientQuestSha256='+legacy.sha(client),'# ServerQuestSha256='+legacy.sha(server),
              '# NavigationCatalogSha256='+legacy.sha(catalog),'# GlobalMapsInfosSha256='+data['source_sha256']]
    Path(output).write_text('\n'.join(comments+[' '.join(map(str,r)) for r in results])+'\n',encoding='ascii')
    report=dict(rows=len(results),teleports=sum(bool(r[9]&1) for r in results),arrivals=sum(bool(r[9]&2) for r in results),
                blocked=blocked,records=audit,gui_verified=False,gameplay_tests_performed=False)
    Path(str(output)+'.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
    return report

if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('client','server','catalog','output','keys','commonconfig'):
        p.add_argument('--'+name,required=True)
    a=p.parse_args();r=build(a.client,a.server,a.catalog,a.output,a.keys,a.commonconfig)
    print(json.dumps({k:v for k,v in r.items() if k!='records'},ensure_ascii=False))
