"""Read real PHX ground cells; never alter stall eligibility or runtime data."""
from pathlib import Path
import sys,struct,json
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import sync_basics as b
root=Path('D:/1.05/server-runtime-ws/bin/commonconfig');found=[]
for row in b.load((root/'setting/scene.txt').read_bytes())[2]:
 if row.get('SceneID') not in ('147','143','174'):continue
 name=row['ConfigName'];file=root/'scene'/name/(name+'.phx')
 if not file.is_file():continue
 p=file.read_bytes();tag,version,mx,my,count=struct.unpack_from('<IIiiI',p);assert version==10,(file,version)
 at=20+256*32+256*4;levels={}
 for _ in range(count):
  zx,zy=struct.unpack_from('<HH',p,at);grids=struct.unpack_from('<i',p,at+36)[0];end=at+97+16*(grids+1);assert end<=len(p)
  for x in range(4):
   for y in range(4):
    index=struct.unpack_from('<H',p,at+4+2*(x*4+y))[0];assert index<=grids
    first,_,_,last=struct.unpack_from('<IIII',p,at+97+16*index);level=(first>>20)&3
    if level and not first&(1<<23) and not last&(1<<28):
     levels.setdefault(level,[]).append({'x':(zx*4+x)*128+64,'y':(zy*4+y)*128+64,'height':(last&4095)*16})
  at=end
 assert at==len(p),(file,at,len(p))
 found.append({'scene':int(row['SceneID']),'config':name,'file':str(file),'levels':{str(k):{'count':len(v),'sample':v[:10]} for k,v in levels.items()}})
Path(sys.argv[1]).write_text(json.dumps(found,indent=2),encoding='utf-8');print(json.dumps(found))
