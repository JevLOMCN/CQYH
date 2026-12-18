"""Join every swven GMI link to native geometry, retaining original records.

Only stage additions when both source/target maps have real native terrain.
"""
from pathlib import Path
import argparse,json,re,struct,collections,math
from audit_settings import table,sha

def point(x,y,z):return [round((131072+.7071*(x-y))*1024),round(.7071*(x+y)*1024),round(z*1024)]
def parse_gmi(path):
    text=Path(path).read_text(encoding='utf-8-sig');maps={};links=[];section=''
    fields=r'ServerID=(\d+), Name=([^,]+), DisplayName=(.*?), Location=X:([-\d.]+),Y:([-\d.]+),Z:([-\d.]+), Radius=([-\d.]+), Yaw=(-?\d+)'
    rx=re.compile(r'srcLinkID=(\d+), FromMapName=([^,]+), ToMapName=([^,]+), From='+fields+r'.*?, To='+fields)
    for line in text.splitlines():
        if line.startswith('PROP '):section='maps' if line.startswith('PROP ExportMaps ') else 'links' if line.startswith('PROP TeleportLinks ') else ''
        if section=='maps' and (m:=re.search(r'ServerID=(\d+), Level=\d+, MapDisplayName=(.*?), MapName=([^,]+),',line)):
            if m[3] in maps and maps[m[3]]['id']!=int(m[1]):raise ValueError('Conflicting client map')
            maps[m[3]]={'id':int(m[1]),'name':m[2]}
        if section=='links' and (m:=rx.search(line)):
            links.append({'clientLink':int(m[1]),'fromMap':m[2],'toMap':m[3],'original':int(m[4]),'sourceName':m[5],
                          'source':point(*map(float,m.group(7,8,9))),'radius':round(float(m[10])*1024),
                          'targetName':m[13],'target':point(*map(float,m.group(15,16,17))),'yaw':(int(m[19])//8+1024)%8192,
                          'targetRadius':round(float(m[18])*1024),'invalid':'IsInvalid=true' in line})
    return text.splitlines()[0].split('=',1)[1],maps,links

class Terrain:
    def __init__(self,path):
        data=path.read_bytes();tag,version,mx,my,count=struct.unpack_from('<IIiiI',data)
        if version!=10:raise ValueError('Unsupported PHX version')
        self.data=data;self.zones={};at=20+256*32+256*4
        for _ in range(count):
            zx,zy=struct.unpack_from('<HH',data,at);grids=struct.unpack_from('<i',data,at+36)[0];end=at+97+16*(grids+1)
            if not at<=end<=len(data):raise ValueError('Invalid PHX bounds')
            self.zones[zx,zy]=(at,grids);at=end
        if at!=len(data):raise ValueError('PHX trailing/truncated data')
    def sample(self,p):
        x,y,z=[v/1024 for v in p];gx,gy=math.floor(x/128),math.floor(y/128);zone=self.zones.get((gx//4,gy//4))
        if not zone:return {'present':False}
        at,grids=zone;index=struct.unpack_from('<H',self.data,at+4+2*((gx%4)*4+gy%4))[0]
        if index>grids:raise ValueError('Invalid PHX cell index')
        if index==0:return {'present':False,'reason':'No native ground-grid identity'}
        first,_,_,last=struct.unpack_from('<IIII',self.data,at+97+16*index)
        visited={index};next_grid=first&127
        # Match CSceneStaticData::GetLowerGrid; support stacked walkable floors.
        while next_grid:
            if next_grid>grids or next_grid in visited:raise ValueError('Invalid PHX layer chain')
            f,_,_,hi=struct.unpack_from('<IIII',self.data,at+97+16*next_grid)
            if math.floor(z/16)<=(hi&4095):break
            visited.add(next_grid);first,last=f,hi;next_grid=first&127
        return {'present':True,'blocked':bool(first&(1<<23) or last&(1<<28)),'groundHeight':((last>>12)&4095)*16,'z':z}

def stage(export,native,common,out):
    out=Path(out);out.mkdir(parents=True,exist_ok=False);common=Path(common)
    data=Path(native).read_bytes();count=struct.unpack_from('<i',data)[0]
    if len(data)!=4+48*count:raise ValueError('Invalid native portal length')
    records=list(struct.iter_unpack('<12i',data[4:]));byid={(r[1],r[0]):r for r in records}
    if len(byid)!=len(records):raise ValueError('Duplicate native portal identity')
    source_sha,maps,links=parse_gmi(export)
    st=table(common/'setting/scene.txt');rows={int(r[st['headers'].index('SceneID')]):dict(zip(st['headers'],r)) for r in st['rows'] if r[0].isdigit()}
    terrains={};mapping={};accepted=[];rejected=[];added=[]
    def ground(scene,p):
        row=rows.get(scene)
        if not row:return {'present':False,'reason':'Missing native scene template'}
        name=row['ConfigName'];path=common/'scene'/name/(name+'.phx')
        if not path.exists():return {'present':False,'reason':'Missing native PHX'}
        if name not in terrains:terrains[name]=Terrain(path)
        return terrains[name].sample(p)
    for link in links:
        row=dict(link);src=maps.get(row['fromMap']);dst=maps.get(row['toMap'])
        if not src or not dst:row['reason']='Missing GMI map identity';rejected.append(row);continue
        scene=src['id'];target=dst['id'];row.update(scene=scene,targetScene=target)
        if row['invalid']:row['reason']='Client marks link invalid';rejected.append(row);continue
        key=(scene,row['clientLink'])
        if key in mapping:row['reason']='Duplicate client scene/link identity';rejected.append(row);continue
        def exact(v):return v[1]==scene and v[6]==target and all(abs(a-b)<= (2*1024 if i==2 else 65*1024) for i,(a,b) in enumerate(zip(row['source'],v[3:6]))) and all(abs(a-b)<=(2*1024 if i==2 else 65*1024) for i,(a,b) in enumerate(zip(row['target'],v[7:10])))
        original=byid.get((scene,row['original']));matches=[v for v in records if v[0]!=20 and exact(v)]
        if original and original[0]!=20 and exact(original):matches=[original]
        if len(matches)>1:row['reason']='Ambiguous exact geometry';rejected.append(row);continue
        if matches:
            ident=matches[0][0];row.update(native=ident,resolution='existing exact geometry');mapping[key]=ident;accepted.append(row);continue
        source_ground=ground(scene,row['source']);target_ground=ground(target,row['target']);row.update(sourceGround=source_ground,targetGround=target_ground)
        if not source_ground.get('present') or not target_ground.get('present'):
            row['reason']='Source/target native terrain absent';rejected.append(row);continue
        if target_ground.get('blocked'):
            row['reason']='Client destination intersects native terrain obstacle';rejected.append(row);continue
        if abs(target_ground['z']-target_ground['groundHeight'])>256:
            row['reason']='Client destination height differs from native PHX';rejected.append(row);continue
        ident=next((v for v in range(1,128) if v!=20 and (scene,v) not in byid),None)
        if not ident or row['radius']<=0:row['reason']='No native ID capacity or invalid radius';rejected.append(row);continue
        v=(ident,scene,row['radius'],*row['source'],target,*row['target'],row['yaw'],row['targetRadius'])
        if not all(-2147483648<=x<=2147483647 for x in v):row['reason']='Native coordinate overflow';rejected.append(row);continue
        records.append(v);byid[scene,ident]=v;row.update(native=ident,resolution='source-bound GMI addition',record=v);mapping[key]=ident;accepted.append(row);added.append(v)
    result=struct.pack('<i',len(records))+data[4:]+b''.join(struct.pack('<12i',*r) for r in added)
    if result[4:len(data)]!=data[4:]:raise ValueError('Original native portal records changed')
    (out/'teleports.bin').write_bytes(result)
    lines=['# WS_TELEPORT_LINK_MAP_V1','# GlobalMapsInfosSha256='+source_sha,'# TeleportsSha256='+sha(result),'# sceneTemplateId\tclientLinkId\tnativeOriginId']+[f'{s}\t{l}\t{v}' for (s,l),v in sorted(mapping.items())]
    (out/'ws-teleport-link-map.txt').write_text('\r\n'.join(lines)+'\r\n',encoding='ascii',newline='')
    report={'clientMaps':len(maps),'clientLinks':len(links),'accepted':accepted,'rejected':rejected,'addedRecords':len(added),'originalRecords':count,'originalRecordsPreserved':True,'deployed':False,'geometryPresenceOnly':True,'runtimeVerified':False}
    (out/'portals.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'maps':len(maps),'links':len(links),'accepted':len(accepted),'added':len(added),'rejected':dict(collections.Counter(r['reason'] for r in rejected))}))
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--export',required=True);p.add_argument('--native',required=True);p.add_argument('--commonconfig',required=True);p.add_argument('--output',required=True);a=p.parse_args();stage(a.export,a.native,a.commonconfig,a.output)
