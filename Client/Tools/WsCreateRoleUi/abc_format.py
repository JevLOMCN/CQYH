from pathlib import Path
import struct,json
class ABC:
 def __init__(self,b):self.b=b;self.i=4;self.labels={};self.sections={};self.parse()
 def u(self):
  v=s=0
  while True:
   x=self.b[self.i];self.i+=1;v|=(x&127)<<s;s+=7
   if not x&128:return v
 def byte(self):x=self.b[self.i];self.i+=1;return x
 def many(self):return [self.u() for _ in range(self.u())]
 def traits(self,owner):
  result=[]
  for _ in range(self.u()):
   name=self.u();k=self.byte();kind=k&15;d={'name':self.mn(name),'name_index':name,'kind':kind,'offset':self.i}
   if kind in [0,6]:
    d.update(slot=self.u(),type=self.u(),value=self.u())
    if d['value']:d['value_kind']=self.byte()
   elif kind in [1,2,3]:d.update(disp=self.u(),method=self.u());self.labels.setdefault(d['method'],[]).append(owner+'.'+d['name'])
   elif kind in [4,5]:d.update(slot=self.u(),value=self.u())
   else:raise ValueError(('trait',kind,self.i))
   if k&64:d['metadata']=self.many()
   result.append(d)
  return result
 def mn(self,k):
  if not k:return '*'
  x=self.multinames[k];return self.strings[x.get('name',0)] if 'name'in x else str(x)
 def parse(self):
  self.poolstart=self.i
  self.ints=[0]+[self.u() for _ in range(max(0,self.u()-1))];self.uints=[0]+[self.u() for _ in range(max(0,self.u()-1))]
  n=self.u();self.i+=max(0,n-1)*8
  self.stringstart=self.i;n=self.u();self.strings=['']
  for _ in range(max(0,n-1)):
   l=self.u();self.strings.append(self.b[self.i:self.i+l].decode('utf-8'));self.i+=l
  self.stringend=self.i;self.namespaces=[None]
  for _ in range(max(0,self.u()-1)):self.namespaces.append((self.byte(),self.u()))
  self.nssets=[None]+[self.many() for _ in range(max(0,self.u()-1))];self.mnstart=self.i;self.multinames=[None]
  for _ in range(max(0,self.u()-1)):
   k=self.byte();x={'kind':k}
   if k in [7,13]:x.update(ns=self.u(),name=self.u())
   elif k in [15,16]:x['name']=self.u()
   elif k in [17,18]:pass
   elif k in [9,14]:x.update(name=self.u(),nsset=self.u())
   elif k in [27,28]:x['nsset']=self.u()
   elif k==29:x.update(base=self.u(),params=self.many())
   else:raise ValueError(('multiname',k,self.i))
   self.multinames.append(x)
  self.mnend=self.i;self.methodstart=self.i;self.methods=[]
  for _ in range(self.u()):
   n=self.u();x={'ret':self.u(),'params':[self.u() for _ in range(n)],'name':self.u(),'flags':self.byte()}
   if x['flags']&8:x['options']=[(self.u(),self.byte()) for _ in range(self.u())]
   if x['flags']&128:x['paramnames']=[self.u() for _ in range(n)]
   self.methods.append(x)
  for _ in range(self.u()):
   self.u();n=self.u()
   for _ in range(n*2):self.u()
  n=self.u();self.instances=[];self.classes=[]
  for j in range(n):
   x={'name':self.u(),'super':self.u(),'flags':self.byte()}
   if x['flags']&8:x['protected']=self.u()
   x['interfaces']=self.many();x['init']=self.u();name=self.mn(x['name']);self.labels.setdefault(x['init'],[]).append(name+'.<init>');x['traits']=self.traits(name);self.instances.append(x)
  for j in range(n):
   x={'init':self.u()};name=self.mn(self.instances[j]['name']);self.labels.setdefault(x['init'],[]).append(name+'.<cinit>');x['traits']=self.traits(name+'$');self.classes.append(x)
  self.scripts=[]
  for j in range(self.u()):
   x={'init':self.u()};self.labels.setdefault(x['init'],[]).append('script'+str(j)+'.<init>');x['traits']=self.traits('script'+str(j));self.scripts.append(x)
  self.bodystart=self.i;self.bodies=[]
  for _ in range(self.u()):
   start=self.i; x={'start':start,'method':self.u(),'max_stack':self.u(),'local_count':self.u(),'init_scope':self.u(),'max_scope':self.u()};x['codelenoffset']=self.i;x['length']=self.u();x['code_offset']=self.i;x['code']=self.b[self.i:self.i+x['length']];self.i+=x['length'];x['exceptions']=[[self.u() for _ in range(5)] for _ in range(self.u())];x['traits']=self.traits('body'+str(x['method']));x['end']=self.i;self.bodies.append(x)
  assert self.i==len(self.b),(self.i,len(self.b))
