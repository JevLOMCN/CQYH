"""Structural checks plus a bounded emulator for only the two emitted AVM2 bodies.
This is not execution in the Shipping client's Scaleform VM.
"""
from pathlib import Path
import copy,json,struct,sys,xml.etree.ElementTree as ET
from abc_format import ABC
from patch_login_skills import swf_tags
from avm2_cfg_check import check as check_cfg
UNDEFINED=object()

def run_method(abc,method,this,args=()):
 body=next(x for x in abc.bodies if x['method']==method);code=body['code'];locals=[UNDEFINED]*body['local_count'];locals[0]=this
 for i,x in enumerate(args,1):locals[i]=x
 stack=[];pc=0;steps=0;maximum=0
 def pop():return stack.pop()
 def truth(x):return True if isinstance(x,(dict,list)) else False if x is UNDEFINED else bool(x)
 def u():
  nonlocal pc
  v=shift=0
  while True:
   x=code[pc];pc+=1;v|=(x&127)<<shift;shift+=7
   if not x&128:return v
 def getprop(name):
  if abc.multinames[name]['kind'] in [27,28]:
   key=pop();obj=pop()
   return obj[key] if isinstance(obj,list) and 0<=int(key)<len(obj) else obj.get(key,UNDEFINED) if isinstance(obj,dict) else UNDEFINED
  obj=pop();field=abc.mn(name)
  if field=='length':return len(obj)
  return obj.get(field,UNDEFINED)
 while pc<len(code):
  steps+=1
  if steps>20000:raise AssertionError('emulator budget exceeded')
  op=code[pc];pc+=1
  if op==0x09:pass
  elif 0xd0<=op<=0xd3:stack.append(locals[op-0xd0])
  elif 0xd4<=op<=0xd7:locals[op-0xd4]=pop()
  elif op==0x62:stack.append(locals[u()])
  elif op==0x63:locals[u()]=pop()
  elif op==0x30:pop()
  elif op==0x49:
   count=u()
   for _ in range(count+1):pop()
  elif op==0x2c:stack.append(abc.strings[u()])
  elif op==0x24:stack.append(int.from_bytes(code[pc:pc+1],'little',signed=True));pc+=1
  elif op==0x20:stack.append(None)
  elif op==0x21:stack.append(UNDEFINED)
  elif op==0x56:
   count=u();items=stack[-count:] if count else []
   if count:del stack[-count:]
   stack.append(items)
  elif op==0x55:
   count=u();items=stack[-count*2:] if count else []
   if count:del stack[-count*2:]
   stack.append(dict(zip(items[::2],items[1::2])))
  elif op in [0x46,0x4f]:
   name=u();count=u();params=stack[-count:] if count else []
   if count:del stack[-count:]
   obj=pop();field=abc.mn(name)
   if field=='split':result=obj.split(params[0])
   elif field=='push':obj.extend(params);result=len(obj)
   else:raise AssertionError(('call',field))
   if op==0x46:stack.append(result)
  elif op==0x66:stack.append(getprop(u()))
  elif op in [0x61,0x68]:
   name=u();value=pop()
   if abc.multinames[name]['kind'] in [27,28]:
    key=pop();obj=pop();obj[key]=value
   else:obj=pop();obj[abc.mn(name)]=value
  elif op==0xa0:
   right=pop();left=pop();stack.append(left+right)
  elif op==0xa4:
   right=pop();left=pop();stack.append(left%right)
  elif op==0x73:stack.append(int(pop()))
  elif op==0xc2:
   index=u();locals[index]+=1
  elif op in [0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19]:
   offset=int.from_bytes(code[pc:pc+3],'little',signed=True);pc+=3
   if op==0x10:take=True
   elif op in [0x11,0x12]:take=truth(pop())==(op==0x11)
   else:
    right=pop();left=pop()
    if op in [0x13,0x19]:take=left==right
    elif op==0x14:take=left!=right
    elif op==0x15:take=left<right
    elif op==0x16:take=left<=right
    elif op==0x17:take=left>right
    elif op==0x18:take=left>=right
   if take:pc+=offset
  elif op==0x47:
   assert not stack,('nonempty return stack',stack)
   return {'steps':steps,'observed_max_stack':maximum,'declared_max_stack':body['max_stack']}
  else:raise AssertionError(('unknown emitted opcode',hex(op),pc-1))
  maximum=max(maximum,len(stack));assert maximum<=body['max_stack'],('stack limit',method,maximum,body['max_stack'])
 raise AssertionError('missing returnvoid')

def main(root):
 report=json.loads((root/'resource-patch-report.json').read_text(encoding='utf-8'))
 a=ABC((root/'LoginWidget.skills-fallback.abc').read_bytes());cfg=[check_cfg(a,1671,constructor=True),check_cfg(a,1670)];obj={};ctor=run_method(a,1671,obj)
 expect=report['skill_defaults'];default=obj['cacheSkillShowArr'];assert len(default)==7
 assert [[x for x in row] for row in default]==[[{k:x[k] for k in ['slotType','iconName','skillID']} for x in expect[c*4:c*4+4]] for c in range(7)]
 cases=[]
 for name,provided in [('null',None),('empty',[]),('null-rows',[None]*7),('short-rows',[[{}]]*7),('missing-fields',[[{}]*4]*7),('empty-icons',[[{'slotType':6,'iconName':'','skillID':1}]*4]*7)]:
  candidate={'cacheSkillShowArr':copy.deepcopy(default)};metrics=run_method(a,1670,candidate,[provided]);assert candidate['cacheSkillShowArr']==default;cases.append({'case':name,**metrics})
 custom=[[{'slotType':6,'iconName':f'custom{c}_{k}','skillID':c*10+k+1} for k in range(4)] for c in range(7)]
 for count in [1,6,7]:
  candidate={'cacheSkillShowArr':copy.deepcopy(default)};metrics=run_method(a,1670,candidate,[custom[:count]]);assert candidate['cacheSkillShowArr'][:count]==custom[:count];assert candidate['cacheSkillShowArr'][count:]==default[count:];cases.append({'case':f'valid-{count}-classes',**metrics})
 original=(root/'LoginWidget.original.gfx').read_bytes();patched=(root/'LoginWidget.skills-fallback.gfx').read_bytes()
 original_tags=swf_tags(original);patched_tags=swf_tags(patched);assert len(original_tags)==len(patched_tags)
 untouched=0
 for old,new in zip(original_tags,patched_tags):
  assert old[0]==new[0]
  if old[0] not in [77,82]:
   assert original[old[1]:old[2]+old[3]]==patched[new[1]:new[2]+new[3]]
   untouched+=1
 metadata=next(t for t in patched_tags if t[0]==77)
 xml=patched[metadata[2]:metadata[2]+metadata[3]]
 assert xml.endswith(b'\0')
 ET.fromstring(xml[:-1].decode('utf-8'))
 final={'cfg_checks':cfg,'constructor':ctor,'setter_cases':cases,'verified_skill_defaults':28,'unchanged_nonmetadata_nonabc_tags':untouched,'metadata_xml_well_formed':True,'metadata_body_bytes':len(xml),'structural_method_count':len(a.methods),'scope':'Conservative emitted-opcode CFG constraints plus a bounded interpreter and ABC/SWF structural checks; not the complete Adobe/Scaleform verifier','shipping_runtime_verified':False}
 (root/'resource-patch-validation.json').write_text(json.dumps(final,indent=2),encoding='utf-8');print(json.dumps(final,indent=2))
if __name__=='__main__':main(Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).parent)
