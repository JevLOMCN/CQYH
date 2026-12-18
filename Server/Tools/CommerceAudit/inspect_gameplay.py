"""Read-only UE3 GamePlayData tagged properties, source supplied by user."""
from pathlib import Path
import struct,json,sys,re
ROOT=Path(sys.argv[1]);b=(ROOT/'GamePlayData.plain.upk').read_bytes();index=json.loads((ROOT/'gameplay-package-index.json').read_text(encoding='utf-8'));names=[x['value'] for x in index['names']]
def i(o):return struct.unpack_from('<i',b,o)[0]
def name(o):
 n,num=struct.unpack_from('<ii',b,o);assert 0<=n<len(names) and 0<=num<1000000;return names[n]+('_'+str(num-1) if num else '')
def fstr(o):
 n=i(o);assert abs(n)<1000000;o+=4;size=n if n>=0 else -n*2;return b[o:o+size].decode('utf-8' if n>=0 else 'utf-16le').rstrip('\0'),o+size

def props(o,limit,depth=0):
 assert depth<12;out=[]
 while o+8<=limit:
  begin=o;n=name(o);o+=8
  if n=='None':return out,o
  t=name(o);size,ai=struct.unpack_from('<ii',b,o+8);o+=16;assert 0<=size<=limit-o,(n,t,size,limit-o)
  extra=None
  if t in ['StructProperty','ByteProperty']:extra=name(o);o+=8
  if t=='BoolProperty':v=b[o];o+=1;assert v<=1
  else:
   start=o;end=o+size;assert end<=limit
   if t=='IntProperty':assert size==4;v=i(o)
   elif t=='ObjectProperty':assert size==4;ref=i(o);v={'ref':ref,'name':index['exports'][ref-1]['name'] if ref>0 else index['imports'][-ref-1]['name'] if ref<0 else None}
   elif t=='FloatProperty':assert size==4;v=struct.unpack_from('<f',b,o)[0]
   elif t=='StrProperty':v,stop=fstr(o);assert stop==end
   elif t=='NameProperty':assert size==8;v=name(o)
   elif t=='ByteProperty':v=name(o) if size==8 else b[o:o+size].hex()
   elif t=='ArrayProperty' and size>=4:
    count=i(o);v={'count':count};assert 0<=count<100000
    try:
     entries=[];pos=o+4
     for _ in range(count):child,pos=props(pos,end,depth+1);entries.append(child)
     assert pos==end;v['entries']=entries
    except (AssertionError,IndexError,UnicodeError,struct.error,ValueError):v['raw_hex']=b[o+4:min(end,o+68)].hex()
   else:v={'raw_hex':b[o:min(end,o+64)].hex()}
   o=end
  out.append({'name':n,'type':t,'array_index':ai,'value':v,'tag_offset':begin,'value_offset':o-size if t!='BoolProperty' else o-1,'size':size,**({'enum_or_struct':extra} if extra else {})})
 raise ValueError('No None terminator')
e=index['exports'][-1];parsed,end=props(e['offset']+4,e['offset']+e['size']);(ROOT/'gameplay-root-properties.json').write_text(json.dumps({'root':e,'consumed':end-e['offset'],'trailing':e['offset']+e['size']-end,'properties':parsed},ensure_ascii=False,indent=2),encoding='utf-8')
for p in parsed:
 if 'menu' in p['name'].lower():
  print('MENU',p['name'],json.dumps(p['value'],ensure_ascii=False)[:18000])
