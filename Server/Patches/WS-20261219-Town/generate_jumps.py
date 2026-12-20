from pathlib import Path
import struct,csv,sys,random,json
from collections import Counter
# Usage: python generate_jumps.py commonconfig output.lua [original_jump.lua]
# Input must be the original script and matching scene data, never a prior output.
root=Path(sys.argv[1])
output=Path(sys.argv[2])
original=Path(sys.argv[3]) if len(sys.argv)>3 else root/'script/item/jump.lua'
if original.resolve()==output.resolve():raise ValueError("Choose a staging file")
if 'local function scrollIndex' in original.read_text('utf-8-sig'):raise ValueError("Expected original jump.lua")
def generate(k,name):
 raw=(root/'scene'/name/(name+'.phx')).read_bytes()
 _,v,_,_,count=struct.unpack_from('<IIiiI',raw)
 assert v==10
 at=20+256*36;cells={};flags=Counter()
 for _ in range(count):
  zx,zy,*ids,n=struct.unpack_from('<HH16Hi',raw,at)
  for j,i in enumerate(ids):
   if not 0<i<=n:continue
   a,b,_,q=struct.unpack_from('<4I',raw,at+97+i*16)
   if q&(1<<28) or a&((1<<23)|(15<<13)|(1<<19)) or b&16:continue
   flags[a>>29&1]+=1
   if a&(1<<29) and k not in exempt:continue
   cells[((zx*4+j//4)<<12)+zy*4+j%4]=(q>>12&4095)*16
  at+=97+16*(n+1)
 left=set(cells);best=[]
 while left:
  todo=[left.pop()]
  for p in todo:
   for adj in (p-1,p+1,p-4096,p+4096):
    if adj in left and abs(cells[p]-cells[adj])<=64:left.remove(adj);todo.append(adj)
  if len(todo)>len(best):best=todo
 rng=random.Random(k);rng.shuffle(best);out=[];used=set()
 for gap in (24,12,6,3,1):
  if len(out)>=224:break
  used={(x//gap,y//gap) for x,y,z in out}
  for p in best:
   x,y=p>>12,p&4095;z=cells[p]
   if (x//gap,y//gap) in used or not z:continue
   if any(abs(cells.get(p+i,-1000)-z)>48 for i in (-4097,-4096,-4095,-1,1,4095,4096,4097)):continue
   used.add((x//gap,y//gap));out.append((x,y,z))
   if len(out)>=256:break
 print(k,name,count,flags,len(best),len(out),flush=True)
 return [[x*128+64,y*128+64,z] for x,y,z in out]
exempt={196,197,198,199,203,223,224,225,226,240,241,245}
maps={}
for r in csv.DictReader((root/'setting/scene.txt').read_text('utf-8-sig').splitlines(),delimiter='\t'):
 key=next(iter(r.values()))
 if not key.isdigit():continue
 k=int(key)
 if (142<=k<=180 and k not in [150,151,152,163,171,174,176,177,179] or 187<=k<=248) and r['Type'] in ['1','5'] and r['CannotUseScroll']!='1':
  maps[str(k)]=generate(k,r['ConfigName'])
m=maps
if len([v for v in m.values() if v])!=78:raise ValueError("Review scene coverage before deployment")
s=original.read_text('utf-8-sig')
# replace after legacy coordinate conversion to keep prediction and jumping consistent.
table=['-- Native PHX grid centers in cm. Specific late dungeons disallow teleport on every grid.',
'local scrollOnly = {[196]=true,[197]=true,[198]=true,[199]=true,[203]=true,[223]=true,[224]=true,[225]=true,[226]=true,[240]=true,[241]=true,[245]=true}',
'local function destinations(flat)',' local list = {}',' for i=1,#flat,3 do list[#list+1]={x=flat[i]*POINT_PER_CM,y=flat[i+1]*POINT_PER_CM,z=flat[i+2]*POINT_PER_CM} end',' return list','end']
for k,v in m.items():
 if not v:continue
 assert len(set(map(tuple,v)))==len(v)
 table+=['JUMP_TABLE['+k+'] = destinations({']+[' '+''.join('%d,%d,%d,'%tuple(p) for p in v[i:i+6]) for i in range(0,len(v),6)]+['})']
s=s.replace('function _get_jump_point','\n'.join(table)+'\n\nfunction _get_jump_point').replace('if not pRole:CanTeleport() then','if not pRole:CanTeleport() and not (scrollOnly[nSceneTempID] and pRole:GetScene():GetSceneTempID()==nSceneTempID) then')
p=output
pick="""local function scrollIndex(role,list,number)
    local i = number % #list + 1
    if #list>1 and math.abs(role:GetX()-list[i].x)<128*POINT_PER_CM and math.abs(role:GetY()-list[i].y)<128*POINT_PER_CM then
        i=i%#list+1
    end
    return i
end
"""
s=s.replace('function _get_jump_point',pick+'function _get_jump_point').replace('(nRandNumber % (#t)) + 1','scrollIndex(pRole,t,nRandNumber)').replace('pRole:GetJumpRandomNumber() % (#t) + 1','scrollIndex(pRole,t,pRole:GetJumpRandomNumber())')
p.write_text(s,'utf-8');print(len([v for v in m.values() if v]),sum(map(len,m.values())))
