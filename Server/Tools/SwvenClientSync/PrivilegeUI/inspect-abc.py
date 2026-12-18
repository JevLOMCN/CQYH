import json,struct
from pathlib import Path
r=Path(__file__).parent;gfx=(r/'candidate/MonthlyCard.gfx').read_bytes();t=next(x for x in json.loads((r/'GFX_INSPECT.json').read_text(encoding='utf-8'))['tags'] if x['type']==82);b=gfx[t['data_offset']:t['data_offset']+t['size']];a=b.index(0,4)+1+4
def u():
 global a
 v=0
 for i in range(5):
  x=b[a];a+=1;v|=(x&127)<<(7*i)
  if not x&128:return v
 raise ValueError('u30')
def byte():
 global a
 x=b[a];a+=1;return x
ints=[0]+[u() for _ in range(max(0,u()-1))];uints=[0]+[u() for _ in range(max(0,u()-1))];ndouble=u();a+=max(0,ndouble-1)*8
ss=['']
for _ in range(max(0,u()-1)):n=u();ss.append(b[a:a+n].decode('utf-8'));a+=n
for _ in range(max(0,u()-1)):byte();u()
for _ in range(max(0,u()-1)):
 for j in range(u()):u()
mn=['']
for _ in range(max(0,u()-1)):
 k=byte()
 if k in (7,13):u();mn.append(ss[u()])
 elif k in (15,16):mn.append(ss[u()])
 elif k in (17,18):mn.append('*')
 elif k in (9,14):mn.append(ss[u()]);u()
 elif k in (27,28):u();mn.append('*')
 elif k==29:
  name=u();args=[u() for j in range(u())];mn.append(mn[name]+'<>')
 else:raise ValueError(k)
methods=[]
for i in range(u()):
 count=u();u()
 for j in range(count):u()
 name=u();flags=byte();methods.append(ss[name])
 if flags&8:
  for j in range(u()):u();byte()
 if flags&128:
  for j in range(count):u()
for _ in range(u()):
 u();n=u()
 for j in range(n*2):u()
names={}
def traits():
 for _ in range(u()):
  name=u();kind=byte();k=kind&15
  if k in (0,6):u();u();v=u();byte() if v else None
  elif k in (1,2,3):u();mid=u();names[mid]=mn[name]
  elif k in (4,5):u();u()
  else:raise ValueError(k)
  if kind&64:
   for j in range(u()):u()
classes=u()
for _ in range(classes):
 u();u();flags=byte()
 if flags&8:u()
 for j in range(u()):u()
 u();traits()
for _ in range(classes):u();traits()
for _ in range(u()):u();traits()
out=[]
for _ in range(u()):
 mid=u();maxstack=u();locals_=u();u();u();length=u();code_offset=t['data_offset']+a;code=b[a:a+length];a+=length
 for j in range(u()):
  for k in range(5):u()
 traits()
 name=names.get(mid,methods[mid]);
 if name in ('UCSetLocalizationData','UCSetPanelData','UpdateMonthlyCardState','UCSelectedMonthlyCard') or 'Remaining' in name or b'\x2c\x86\x0d' in code:
  out.append({'method':mid,'name':name,'code':code.hex(),'gfx_code_offset':code_offset})
  print(mid,name,code.hex())
print('strings relevant',[(i,x) for i,x in enumerate(ss) if x in ['%s','replace','remainingTime','remainingDays']]);print('multinames relevant',[(i,x) for i,x in enumerate(mn) if x in ['replace','remainingTime','remainingDays']]);print('parsed',a,len(b))
(r/'ABC_METHODS.json').write_text(json.dumps({'methods':out,'strings':ss,'multinames':mn},ensure_ascii=False,indent=2),encoding='utf-8')
