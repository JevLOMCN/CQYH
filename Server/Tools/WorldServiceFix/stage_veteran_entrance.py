"""Move only quest veteran6763 to the user supplied minimap position; no deployment."""
from pathlib import Path
import struct,json,hashlib,math
from audit_world_services import scn
ROOT=Path(r'D:/1.05/1.05CQYH/CQYH')
RUNTIME=Path(r'D:/1.05/releases/ws-release-20261201-v2/runtime')
OUT=Path(r'D:/1.05/compat-audit-20261203/veteran-entrance')

def main():
 OUT.mkdir(exist_ok=True,parents=True)
 # Minimap shows int(old-world cm /100), not native grid. Use the requested
 # display cell's center, then the same cell-center snap as CScene::FindValidPos.
 ox,oy=59250,78250
 x=int(131072+(ox-oy)*.7071)//128*128+64
 y=int((ox+oy)*.7071)//128*128+64
 ui=[int(((x-131072)+y)/math.sqrt(2)/100),int((y-(x-131072))/math.sqrt(2)/100)]
 assert ui==[592,782],ui
 raw=(RUNTIME/'bin/commonconfig/scene/Mir_Dg05/Mir_Dg05.phx').read_bytes()
 _,version,mx,my,count=struct.unpack_from('<IIiiI',raw);assert version==10
 at=20+256*32+256*4;height=None
 for _ in range(count):
  zx,zy=struct.unpack_from('<HH',raw,at);grids=struct.unpack_from('<i',raw,at+36)[0]
  if (x//512,y//512)==(zx,zy):
   index=struct.unpack_from('<H',raw,at+4+2*((x//128%4)*4+y//128%4))[0]
   a,b,c,d=struct.unpack_from('<4I',raw,at+97+16*index)
   assert not(a&(1<<23)) and not(d&(1<<28)), 'requested cell blocked'
   height=(d&4095)*16
  at+=97+16*(grids+1)
 assert height is not None
 manifest={'scene_id':146,'user_area_name':'沃玛寺庙入口','client_display':[592,782],'native_cm':[x,y,height],'ai':6135,'gameplay_verified':False,'gui_verified':False,'sources':{}}
 rel=Path('commonconfig/scene/Mir_Dg05/Mir_Dg05.scn')
 for label,p in {'runtime':RUNTIME/'bin'/rel,'repo':ROOT/'Server/NewServer/bin'/rel}.items():
  raw=p.read_bytes();points=scn(p);blocks=[];original_other=[]
  for i in range(struct.unpack_from('<i',raw,8)[0]):
   kind,size,offset=struct.unpack_from('<iii',raw,12+i*12);blocks.append([kind,raw[offset:offset+size]])
  original_other=[(kind,data) for kind,data in blocks if kind!=1]
  single=next(b for b in blocks if b[0]==1);count=struct.unpack_from('<i',single[1])[0];payload=bytearray(single[1][4:]);assert len(payload)==count*148
  matches=[i for i in range(count) if struct.unpack_from('<i',payload,i*148)[0]==6763];assert len(matches)<=1
  if matches:index=matches[0];ident=struct.unpack_from('<i',payload,index*148+4)[0]
  else:index=count;count+=1;payload.extend(bytes(148));ident=max(q['id'] for q in points if q['kind']=='single')+1
  record=bytearray(148);struct.pack_into('<ii',record,0,6763,ident)
  struct.pack_into('<iii',record,16,x*1024,y*1024,height*1024)
  struct.pack_into('<i',record,44,6135)
  struct.pack_into('<iiiii',record,56,1,1,1,10000,10000)
  payload[index*148:(index+1)*148]=record;single[1]=struct.pack('<i',count)+payload
  offset=12+12*len(blocks);heads=[];bodies=[]
  for kind,data in blocks:heads.append(struct.pack('<iii',kind,len(data),offset));bodies.append(data);offset+=len(data)
  candidate=raw[:12]+b''.join(heads)+b''.join(bodies);target=OUT/(label+'-Mir_Dg05.scn');target.write_bytes(candidate)
  after=scn(target);npc=[q for q in after if q['kind']=='single' and q['templates']==[6763]]
  assert len(npc)==1 and npc[0]['ai']==6135 and npc[0]['auto']==npc[0]['respawn']==1
  for old in points:
   if old['kind']=='single' and old['templates']==[6763]:continue
   assert any({k:v for k,v in new.items() if k!='record_offset'}=={k:v for k,v in old.items() if k!='record_offset'} for new in after)
  parsed=[]
  for i in range(struct.unpack_from('<i',candidate,8)[0]):
   kind,size,at=struct.unpack_from('<iii',candidate,12+i*12)
   if kind!=1:parsed.append((kind,candidate[at:at+size]))
  assert parsed==original_other
  manifest['sources'][label]={'path':str(p),'before':hashlib.sha256(raw).hexdigest(),'after':hashlib.sha256(candidate).hexdigest(),'point_id':ident}
 (OUT/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
 print(json.dumps(manifest,ensure_ascii=True,indent=2))
if __name__=='__main__':main()
