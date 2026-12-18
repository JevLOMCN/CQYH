"""Read-only real PHX landing selection; no teleport/collision bypass."""
from pathlib import Path
import struct,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'WsSettingsSync'))
import sync_basics as tables

def blink_landing(c):
    root=Path(r'D:\1.05\server-runtime-ws\bin\commonconfig')
    row=next(r for r in tables.load((root/'setting/scene.txt').read_bytes())[2] if r.get('SceneID')==str(c.scene))
    name=row['ConfigName'];path=root/'scene'/name/(name+'.phx');raw=path.read_bytes()
    _,version,_,_,count=struct.unpack_from('<IIiiI',raw);assert version==10
    sx,sy=c.position[0]//32,c.position[1]//32
    points={(sx,sy)}
    for distance in range(5,0,-1):
        for dx,dy in ((1,0),(0,1),(-1,0),(0,-1)):points.add((sx+dx*distance,sy+dy*distance))
    at=20+256*32+256*4;cells={}
    for _ in range(count):
        zx,zy=struct.unpack_from('<HH',raw,at);n=struct.unpack_from('<i',raw,at+36)[0]
        for x in range(4):
            for y in range(4):
                key=(zx*4+x,zy*4+y)
                if key not in points:continue
                idx=struct.unpack_from('<H',raw,at+4+2*(x*4+y))[0]
                first,_,_,last=struct.unpack_from('<IIII',raw,at+97+16*idx)
                # Index0 is the empty placeholder, not a valid floor even
                # though its zero-filled flags do not say "blocked".
                cells[key]={'index':idx,'height':last&4095,'volume':(first>>13)&3,'blocked':bool(first&(1<<23) or last&(1<<28))}
        at+=97+16*(n+1)
    origin=cells[(sx,sy)];occupied=set(c.actors.values())
    for distance in range(5,0,-1):
        for dx,dy in ((1,0),(0,1),(-1,0),(0,-1)):
            key=(sx+dx*distance,sy+dy*distance);cell=cells.get(key);point=(key[0]*32+16,key[1]*32+16)
            if cell and cell['index'] and not cell['blocked'] and cell['volume']==0 and cell['height']==origin['height'] and point not in occupied:
                return point,{'file':str(path),'origin':origin,'destination':cell,'distance_grids':distance}
    raise AssertionError('No verified same-height floor within five grids')


def runtime_stamp():
    import hashlib
    root=Path(r'D:\1.05\server-runtime-ws')
    return {'gs_sha256':hashlib.sha256((root/'bin/gameserver/gameserver64_d.exe').read_bytes()).hexdigest()}

def combat_landing(c,radius=3):
    """Choose a real open square; ranged hits do not prove melee path access."""
    root=Path(r'D:\1.05\server-runtime-ws\bin\commonconfig')
    row=next(r for r in tables.load((root/'setting/scene.txt').read_bytes())[2] if r.get('SceneID')==str(c.scene))
    name=row['ConfigName'];path=root/'scene'/name/(name+'.phx');raw=path.read_bytes()
    assert struct.unpack_from('<I',raw,4)[0]==10
    count=struct.unpack_from('<I',raw,16)[0];at=20+256*32+256*4;cells={}
    for _ in range(count):
        x,y=struct.unpack_from('<HH',raw,at);n=struct.unpack_from('<i',raw,at+36)[0]
        for dx in range(4):
            for dy in range(4):
                idx=struct.unpack_from('<H',raw,at+4+2*(dx*4+dy))[0]
                if not idx:continue
                first,_,_,last=struct.unpack_from('<IIII',raw,at+97+16*idx)
                if (first>>13)&3 or first&(1<<23) or last&(1<<28):continue
                cells[(x*4+dx,y*4+dy)]=last&4095
        at+=97+16*(n+1)
    sx,sy=c.position[0]//32,c.position[1]//32
    spots=[(x,y) for x,y in cells if abs(x-sx)+abs(y-sy)<100 and all(cells.get((x+dx,y+dy))==cells[(x,y)] for dx in range(-radius,radius+1) for dy in range(-radius,radius+1))]
    assert spots,'No verified open combat square'
    x,y=min(spots,key=lambda v:abs(v[0]-sx)+abs(v[1]-sy))
    return (x*32+16,y*32+16),{'file':str(path),'radius_grids':radius,'height':cells[(x,y)],'grid':(x,y)}
