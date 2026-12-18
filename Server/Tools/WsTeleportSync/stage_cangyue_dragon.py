"""Append source-bound portals; never replace old identities or guess nearby links.

Offline inputs: GmiExport log, baseline teleports.bin/map, actual GMI asset.
Writes private candidates only. Run generate.cjs afterwards for independent geometry validation.
"""
import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

PREFIX = ('MirPb04', 'MirDg13', 'MirDg14', 'MirDg15', 'MirDg12')
OLD_NATIVE = 'EF8C68FEA1DB2C4F23E497E8A4864E4271253951D5697763D2A2F5436F6C5DFF'
GMI_SHA = 'D23A5606C60CB32EC2C8E8D6E8AB48FC3E87DFCFED9DAB114B16C1573EBF062F'

def sha(b):
    return hashlib.sha256(b).hexdigest().upper()

def point(x, y, z):
    return [round((131072 + .7071 * (x-y))*1024), round(.7071*(x+y)*1024), round(z*1024)]

def portal_levels(data):
    """Only portal metadata, independently per baseline; preserve queue/NPC levels."""
    lines = data.splitlines(keepends=True)
    header = lines[0].decode('utf-8-sig').rstrip('\r\n').split('\t')
    name,lo,hi = map(header.index, ('ExportMapName','MinPortalLevel','MaxPortalLevel'))
    changes = []
    for i,line in enumerate(lines[1:],1):
        parts = line.rstrip(b'\r\n').split(b'\t')
        if len(parts) == len(header) and parts[name].decode('utf8').startswith(PREFIX):
            changes.append(dict(scene=int(parts[0]), oldMin=parts[lo].decode(),oldMax=parts[hi].decode(),newMin=0,newMax=99999))
            parts[lo],parts[hi] = b'0',b'99999'
            lines[i] = b'\t'.join(parts)+line[len(line.rstrip(b'\r\n')):]
    assert len(changes) == 32
    return b''.join(lines),changes

def main():
    p = argparse.ArgumentParser()
    for n in ('export', 'native', 'mapping', 'gmi', 'out'):
        p.add_argument('--'+n, type=Path, required=True)
    p.add_argument('--scene',type=Path,help='Optional baseline scene.txt; writes scene.txt and level changes into output')
    a = p.parse_args()
    text = a.export.read_text(encoding='utf-8-sig')
    assert sha(a.gmi.read_bytes()) == GMI_SHA
    assert text.startswith('SOURCE_SHA256='+GMI_SHA)
    old = a.native.read_bytes()
    assert sha(old) == OLD_NATIVE
    assert len(old) == 4+struct.unpack_from('<i', old)[0]*48
    native = { (v[1],v[0]):v for v in struct.iter_unpack('<12i',old[4:]) }
    assert len(native) == struct.unpack_from('<i',old)[0]
    maps = {}
    section = False
    for line in text.splitlines():
        if line.startswith('PROP '):
            section = line.startswith('PROP ExportMaps ')
        if section:
            m = re.search(r'ServerID=(\d+), Level=\d+, MapDisplayName=.*?, MapName=([^,]+),',line)
            if m:
                assert m[2] not in maps or maps[m[2]] == int(m[1])
                maps[m[2]] = int(m[1])
    fields = r'ServerID=(\d+), Name=([^,]+), DisplayName=(.*?), Location=X:([-\d.]+),Y:([-\d.]+),Z:([-\d.]+), Radius=([-\d.]+), Yaw=(-?\d+)'
    pattern = re.compile(r'srcLinkID=(\d+), FromMapName=([^,]+), ToMapName=([^,]+), From='+fields+r'.*?, To='+fields)
    rows = []
    all_links = []
    for line in text.splitlines():
        m = pattern.search(line)
        if m:
            all_links.append(m)
            if m[2].startswith(PREFIX) or m[3].startswith(PREFIX):
                assert 'IsInvalid=true' not in line
                rows.append(m)
    assert len(rows) == 78
    old_map = {}
    for line in a.mapping.read_text(encoding='ascii').splitlines():
        if line and not line.startswith('#'):
            scene,link,orig = map(int,line.split('\t'))
            old_map[(scene,link)] = orig
    assert len(old_map) == 465
    # Confirm native yaw convention from every already verified client link.
    yaw_checked = 0
    for m in all_links:
        k = (maps[m[2]],int(m[1]))
        if k in old_map:
            assert native[(k[0],old_map[k])][10] == (int(m[19])//8+1024)%8192
            yaw_checked += 1
    assert yaw_checked == 465
    added = []
    mapping = dict(old_map)
    for m in rows:
        scene,target,link = maps[m[2]],maps[m[3]],int(m[1])
        assert (scene,link) not in mapping
        ident = next(i for i in range(1,128) if i != 20 and (scene,i) not in native)
        radius = round(float(m[10])*1024)
        assert radius > 0
        src = point(*map(float,m.group(7,8,9)))
        dst = point(*map(float,m.group(15,16,17)))
        v = [ident,scene,radius,*src,target,*dst,(int(m[19])//8+1024)%8192,round(float(m[18])*1024)]
        assert len(v) == 12 and all(-2147483648 <= x <= 2147483647 for x in v)
        native[(scene,ident)] = v
        mapping[(scene,link)] = ident
        added.append(dict(scene=scene, link=link, native=ident, fromMap=m[2], toMap=m[3],
                          sourceObject=m[5], targetObject=m[13], sourceName=m[6], targetName=m[14], record=v,
                          actor_min_level=0, actor_max_level=99999))
    result = struct.pack('<i',len(native))+old[4:]+b''.join(struct.pack('<12i',*r['record']) for r in added)
    assert result[4:len(old)] == old[4:]
    a.out.mkdir(parents=True,exist_ok=True)
    (a.out/'teleports.bin').write_bytes(result)
    lines = ['# WS_TELEPORT_LINK_MAP_V1','# GlobalMapsInfosSha256='+GMI_SHA,
             '# TeleportsSha256='+sha(result),'# sceneTemplateId\tclientLinkId\tnativeOriginId']
    lines += [f'{s}\t{l}\t{o}' for (s,l),o in sorted(mapping.items())]
    (a.out/'ws-teleport-link-map.txt').write_bytes(('\r\n'.join(lines)+'\r\n').encode('ascii'))
    manifest = dict(old_native_sha=OLD_NATIVE,new_native_sha=sha(result),gmi_sha=GMI_SHA,
                    old_native_records=len(native)-len(added),new_native_records=len(native),
                    old_mappings=len(old_map),new_mappings=len(mapping),yaw_checks=yaw_checked,
                    old_records_preserved=True,old_mappings_preserved=True,added=added,
                    gameplay_verified=False,gui_verified=False)
    (a.out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
    if a.scene:
        scene,changes = portal_levels(a.scene.read_bytes())
        (a.out/'scene.txt').write_bytes(scene)
        (a.out/'scene-level-changes.json').write_text(json.dumps(changes,indent=2),encoding='utf8')
    print(json.dumps({k:v for k,v in manifest.items() if k!='added'},indent=2))

if __name__ == '__main__':
    main()
