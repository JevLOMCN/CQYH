from pathlib import Path
import struct,json
p=Path(__file__).with_name('candidate')/'MonthlyCard.gfx';b=p.read_bytes();pos=8+(5+(b[8]>>3)*4+7)//8+4
tags=[];strings=[]
def u30(buf,at):
 n=0
 for shift in range(0,35,7):
  v=buf[at];at+=1;n|=(v&127)<<shift
  if not v&128:return n,at
 raise ValueError('u30')
while pos<len(b):
 begin=pos;tag=struct.unpack_from('<H',b,pos)[0];pos+=2;kind=tag>>6;size=tag&63
 if size==63:size=struct.unpack_from('<I',b,pos)[0];pos+=4
 data=b[pos:pos+size];tags.append({'type':kind,'offset':begin,'data_offset':pos,'size':size})
 if kind==82:
  a=4+data.index(0,4)+1-4;minor,major=struct.unpack_from('<HH',data,a);a+=4
  for typ in ['int','uint','double']:
   count,a=u30(data,a)
   if typ=='double':a+=max(0,count-1)*8
   else:
    for n in range(1,count):v,a=u30(data,a)
  count,a=u30(data,a)
  for n in range(1,count):
   size0,a=u30(data,a);s=data[a:a+size0].decode('utf-8');strings.append({'index':n,'offset':pos+a,'len':size0,'text':s});a+=size0
  print('ABC',minor,major,'strings',count)
 pos+=size
 if kind==0:break
out={'tags':tags,'strings':strings};Path(__file__).with_name('GFX_INSPECT.json').write_text(json.dumps(out,ensure_ascii=False,indent=2),encoding='utf-8')
for s in strings:
 if '30' in s['text'] or '\u5929' in s['text'] or 'buy' in s['text'].lower() or 'card' in s['text'].lower():print(json.dumps(s,ensure_ascii=True))
for needle in ['\u4e7030\u5929','30\u5929','\u8d2d\u4e70']:
 at=0
 while True:
  at=b.find(needle.encode(),at)
  if at<0:break
  print('literal',ascii(needle),hex(at),repr(b[max(0,at-80):at+100]));at+=1
