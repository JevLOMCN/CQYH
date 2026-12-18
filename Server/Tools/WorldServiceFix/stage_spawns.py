"""Append missing single spawns; preserve every existing SCN block/record."""
from pathlib import Path
import json,struct
from stage_services import ROOT as LIVE_ROOT,OUT
from audit_world_services import scn,table
def main():
    deployment=Path(r'D:\1.05\compat-audit-20261127\world-services-deployment-20261129.json')
    baseline=deployment.with_name('world-services-baseline-20261129.json')
    if deployment.exists() and not baseline.exists():baseline.write_bytes(deployment.read_bytes())
    if baseline.exists():deployment=baseline
    # Rebuild from the first saved baseline, never erase an earlier change manifest.
    ROOT=Path(json.loads(deployment.read_text(encoding='utf-8-sig'))['backup'])/'config' if deployment.exists() else LIVE_ROOT
    def source(rel):
        for backup in sorted(deployment.parent.glob('world-services-backup-*')):
            if (backup/'config'/rel).exists():return backup/'config'/rel
        return ROOT/rel if (ROOT/rel).exists() else LIVE_ROOT/rel
    scenes={int(r['SceneID']):r for r in table(source('setting/scene.txt')) if r.get('SceneID','').isdigit()}
    npcs={int(r['TemplateID']):r for r in table(source('setting/npc.txt')) if r.get('TemplateID','').isdigit()}
    changes=[]
    # Exact reference guard positions are native, one-based 128 cm grid cells.
    additions=[(102,8237,947,476),(102,6609,966,458),(147,7119,929,516),(143,7119,1087,610),
               (146,6766,None,None),(143,6155,None,None),
               (223,6117,None,None),(223,6118,None,None),(223,6228,None,None),
               (143,8461,None,None),(143,6760,None,None),(123,8239,None,None),(111,6421,None,None),
               (55,5273,None,None),(66,5657,None,None),(244,5283,None,None),(231,5148,None,None)]
    grouped={}
    for mid,npc,gx,gy in additions:grouped.setdefault(mid,[]).append((npc,gx,gy))
    for mid,entries in grouped.items():
        name=scenes[mid]['ConfigName'];rel=Path('scene')/name/(name+'.scn');raw=source(rel).read_bytes();points=scn(source(rel))
        blocks=[]
        for i in range(struct.unpack_from('<i',raw,8)[0]):
            kind,size,offset=struct.unpack_from('<iii',raw,12+i*12);blocks.append([kind,raw[offset:offset+size]])
        single=next(b for b in blocks if b[0]==1);count=struct.unpack_from('<i',single[1])[0];payload=bytearray(single[1][4:])
        used={p['id'] for p in points if p['kind']=='single'}
        assert all(0<=ident<1024 for ident in used),'Invalid baseline single-point ID'
        for entry_index,(npc,gx,gy) in enumerate(entries):
            if any(npc in p['templates'] for p in points):continue
            boss=npcs[npc]['ActorType']=='6'
            candidates=[p for p in points if any(npcs.get(t,{}).get('ActorType')==('5' if boss else '4') for t in p['templates'])]
            if mid==146 and npc==6766:candidates=[p for p in points if 6761 in p['templates']]
            if gx is not None:
                x,y=(round((v-.5)*128*1024) for v in (gx,gy))
                p=min(candidates,key=lambda p:(p['x']-x)**2+(p['y']-y)**2);z=p['z'];position_source='reference guard grid; nearest authored NPC height'
            else:
                # Reconstructed positions use an authored, occupied navigation point.
                p=candidates[len(candidates)//2] if boss else candidates[0]
                x,y,z=(p[k] for k in ('x','y','z'));position_source='authored existing monster point' if boss else 'beside authored quest NPC'
                if not boss:x+=256*1024*(entry_index+1)
            ident=max(used,default=0)+1
            assert ident<1024,'Single-point ID capacity exceeded'
            used.add(ident)
            record=bytearray(148);struct.pack_into('<ii',record,0,npc,ident)
            struct.pack_into('<iii',record,16,x,y,z);struct.pack_into('<HH',record,28,512 if boss else 0,0)
            record[32]=0;struct.pack_into('<i',record,56,1 if boss else 0)
            if npc==6766:struct.pack_into('<i',record,44,9000)
            respawn=3600000 if boss else 10000
            struct.pack_into('<iiii',record,60,1,1,respawn,respawn)
            payload.extend(record);count+=1
            changes.append({'map':mid,'npc':npc,'point_id':ident,'native_cm':[v/1024 for v in (x,y,z)],'position_source':position_source,'respawn_ms':respawn})
        single[1]=struct.pack('<i',count)+payload
        offset=12+12*len(blocks);headers=[];bodies=[]
        for kind,data in blocks:headers.append(struct.pack('<iii',kind,len(data),offset));bodies.append(data);offset+=len(data)
        target=OUT/rel;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(raw[:12]+b''.join(headers)+b''.join(bodies))
        assert len(scn(target))==len(points)+sum(c['map']==mid for c in changes)
    (OUT/'spawn-manifest.json').write_text(json.dumps(changes,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps(changes,ensure_ascii=True))
if __name__=='__main__':
    from pathlib import Path
    main()


