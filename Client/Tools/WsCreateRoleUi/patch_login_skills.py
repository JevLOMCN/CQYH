"""WS login resource-only seven-class skill defaults; no live deployment."""
from pathlib import Path
import argparse,hashlib,json,re,struct,sys
from abc_format import ABC
REPO=Path(__file__).resolve().parents[3]

def u30(value):
 out=bytearray()
 while value>=128:out.append((value&127)|128);value>>=7
 out.append(value);return bytes(out)

class Code:
 def __init__(self):self.b=bytearray();self.labels={};self.fix=[]
 def op(self,op,*values):
  self.b.append(op)
  for v in values:self.b+=u30(v)
  return self
 def byte(self,n):self.b+=bytes([0x24,n&255]);return self
 def local(self,n):
  return self.op(0xd0+n) if n<4 else self.op(0x62,n)
 def store(self,n):
  return self.op(0xd4+n) if n<4 else self.op(0x63,n)
 def label(self,name):self.labels[name]=len(self.b);self.b.append(0x09);return self
 def branch(self,op,name):self.b.append(op);self.fix.append((len(self.b),name));self.b+=bytes(3);return self
 def done(self):
  for pos,name in self.fix:self.b[pos:pos+3]=(self.labels[name]-pos-3).to_bytes(3,'little',signed=True)
  return bytes(self.b)

def swf_tags(swf):
 nbits=swf[8]>>3;pos=8+(5+nbits*4+7)//8+4;records=[]
 while pos+2<=len(swf):
  start=pos;v=struct.unpack_from('<H',swf,pos)[0];pos+=2;tag=v>>6;length=v&63
  if length==63:length=struct.unpack_from('<I',swf,pos)[0];pos+=4
  records.append((tag,start,pos,length));pos+=length
  if tag==0:break
 if pos!=len(swf):raise ValueError('SWF tag boundary mismatch')
 return records

def tag_bytes(kind,body):
 return struct.pack('<HI',(kind<<6)|63,len(body))+body if len(body)>=63 else struct.pack('<H',(kind<<6)|len(body))+body

def run(args):
 global ROOT
 ROOT=args.output_dir.resolve()
 if ROOT==args.input.resolve() or ROOT.is_relative_to(args.input.resolve()):
  raise ValueError('Output must be a separate analysis directory')
 sys.path.insert(0,str(REPO/'Server/Tools/WsSettingsSync'));import ws_settings_sync as crypto
 original_encrypted=args.input.read_bytes()
 expected='fc4fb74655db0760b2935a22d6f91adab7b0dfc717fdec588caf283463d8071f'
 if hashlib.sha256(original_encrypted).hexdigest()!=expected:
  raise ValueError('Input is already patched or differs from the frozen WS UI_Login version')
 tables=crypto.load_tables(args.keys,None)
 data=crypto.decrypt(original_encrypted,tables)
 if hashlib.sha256(data).hexdigest()!='a561e3d739d19ca1bb14a482b1f27d06dba4f7fbbefe4a713ab520d5653086ea':
  raise ValueError('WS decryption/profile validation failed')
 ROOT.mkdir(parents=True,exist_ok=True)
 (ROOT/'UI_Login.original.plain.upk').write_bytes(data)
 gfxpos=data.find(b'GFX');gfxlen=struct.unpack_from('<I',data,gfxpos+4)[0];swf=data[gfxpos:gfxpos+gfxlen]
 (ROOT/'LoginWidget.original.gfx').write_bytes(swf)
 tags=swf_tags(swf);abc_record=next(r for r in tags if r[0]==82);metadata=next(r for r in tags if r[0]==77)
 abc_body=swf[abc_record[2]:abc_record[2]+abc_record[3]];prefix_end=abc_body.find(b'\0',4)+1;abc_bytes=abc_body[prefix_end:];a=ABC(abc_bytes)
 source=args.source_cpp.read_text(encoding='utf-8-sig')
 icons=re.findall(r'TEXT\("([^"]+)"\)',source.split('s_SkillIcons[7][4] = {',1)[1].split('static const TCHAR* s_Totem',1)[0]);ids=list(map(int,re.findall(r'\d+',source.split('s_SkillIds[7][4] = {',1)[1].split('static const TCHAR* s_SkillIcons',1)[0])))
 assert len(icons)==len(ids)==28
 formal='MMO_UIIcon.Formal_SkillIcon.';root='MMO_UIIcon.'
 assert all(x.startswith(formal) for i,x in enumerate(icons) if i!=15)
 assert icons[15]==root+'Archer_ChaosShot'
 tails=[x.removeprefix(formal) if i!=15 else x.removeprefix(root) for i,x in enumerate(icons)]
 packed='|'.join(t+':'+str(n) for t,n in zip(tails,ids))
 old_strings=len(a.strings);strings=a.strings.copy()
 def string(value):
  if value in strings:return strings.index(value)
  strings.append(value);return len(strings)-1
 data_index=string(packed);pipe=string('|');colon=string(':');formal_index=string(formal);root_index=string(root)
 # Existing AS3 built-in methods and private cache field, verified in this ABC.
 split=1856;push=1858;length=385;dynamic=2181;cache=1348
 assert a.mn(split)=='split' and a.mn(push)=='push' and a.mn(cache)=='cacheSkillShowArr'
 # Constructor locals: 0=this, 1=flat, 2=all, 3=index, 4=current class, 5=pair.
 c=Code();c.local(0).op(0x30).local(0).op(0x49,0)
 c.op(0x2c,data_index).op(0x2c,pipe).op(0x46,split,1).store(1)
 c.op(0x56,0).store(2).byte(0).store(3).branch(0x10,'test')
 c.label('loop').local(3).byte(4).op(0xa4).branch(0x11,'has_group')
 c.op(0x56,0).store(4).local(2).local(4).op(0x4f,push,1)
 c.label('has_group').local(1).local(3).op(0x66,dynamic).op(0x2c,colon).op(0x46,split,1).store(5)
 c.local(4).op(0x2c,string('slotType')).byte(6).op(0x2c,string('iconName'))
 c.local(3).byte(15).branch(0x14,'formal')
 c.op(0x2c,root_index).branch(0x10,'prefix_ready')
 c.label('formal').op(0x2c,formal_index)
 c.label('prefix_ready').local(5).byte(0).op(0x66,dynamic).op(0xa0)
 c.op(0x2c,string('skillID')).local(5).byte(1).op(0x66,dynamic).op(0x73).op(0x55,3).op(0x4f,push,1)
 c.op(0xc2,3).label('test').local(3).byte(28).branch(0x15,'loop')
 c.local(0).local(2).op(0x68,cache).op(0x47)
 ctor=c.done()
 # The setter merges complete class rows. Null/empty/legacy-six arrays cannot
 # erase defaults for other classes. Valid externally supplied 4-slot rows win.
 c=Code();c.local(0).op(0x30).local(1).branch(0x12,'end').byte(0).store(2).branch(0x10,'test')
 c.label('loop').local(1).local(2).op(0x66,dynamic).store(3)
 c.local(3).branch(0x12,'next').local(3).op(0x66,length).byte(4).branch(0x15,'next')
 c.byte(0).store(4).branch(0x10,'slot_test')
 c.label('slot_loop').local(3).local(4).op(0x66,dynamic).store(5)
 c.local(5).branch(0x12,'next')
 c.local(5).op(0x66,110).branch(0x12,'next')
 c.local(5).op(0x66,2013).branch(0x12,'next')
 c.local(5).op(0x66,2013).op(0x73).byte(0).branch(0x16,'next')
 c.local(5).op(0x66,112).op(0x21).branch(0x19,'next')
 c.local(5).op(0x66,112).op(0x20).branch(0x19,'next')
 c.op(0xc2,4).label('slot_test').local(4).byte(4).branch(0x15,'slot_loop')
 c.local(0).op(0x66,cache).local(2).local(3).op(0x61,dynamic)
 c.label('next').op(0xc2,2).label('test').local(2).local(1).op(0x66,length).branch(0x18,'end')
 c.local(2).byte(7).branch(0x15,'loop').label('end').op(0x47)
 setter=c.done()
 bodies={b['method']:b for b in a.bodies}
 assert bodies[1671]['code']==bytes.fromhex('d030d0490047')
 assert bodies[1670]['code']==bytes.fromhex('d030d0d168c40a47')
 def method(b,newcode,stack,locals):
  assert not b['exceptions'] and not b['traits']
  return b''.join(u30(x) for x in [b['method'],stack,locals,b['init_scope'],b['max_scope'],len(newcode)])+newcode+b'\0\0'
 newpool=u30(len(strings))+b''.join(u30(len(x.encode('utf-8')))+x.encode('utf-8') for x in strings[1:])
 pieces=[];pos=0
 replacements=[(a.stringstart,a.stringend,newpool),(bodies[1670]['start'],bodies[1670]['end'],method(bodies[1670],setter,4,6)),(bodies[1671]['start'],bodies[1671]['end'],method(bodies[1671],ctor,9,6))]
 for begin,end,new in sorted(replacements):pieces+=[abc_bytes[pos:begin],new];pos=end
 pieces.append(abc_bytes[pos:]);newabc=b''.join(pieces);verified=ABC(newabc)
 assert len(verified.methods)==len(a.methods) and len(verified.bodies)==len(a.bodies)
 for old in a.bodies:
  if old['method'] not in [1670,1671]:assert old['code']==next(b['code'] for b in verified.bodies if b['method']==old['method'])
 abctag=tag_bytes(82,abc_body[:prefix_end]+newabc);growth=len(abctag)-(abc_record[2]+abc_record[3]-abc_record[1])
 # Keep uncompressed GFX and all package/object offsets unchanged. Only replace
 # authoring metadata XML with a small valid XML document plus whitespace.
 meta_size=metadata[3]-growth;assert meta_size>=5,(growth,metadata[3])
 meta=tag_bytes(77,b'<x/>'+b' '*(meta_size-5)+b'\0')
 parts=[];pos=0
 for tag,st,body,n in tags:
  parts.append(swf[pos:st]);parts.append(abctag if tag==82 else meta if tag==77 else swf[st:body+n]);pos=body+n
 parts.append(swf[pos:]);patched=b''.join(parts);assert len(patched)==len(swf)
 assert patched[:8]==swf[:8];swf_tags(patched)
 result=data[:gfxpos]+patched+data[gfxpos+gfxlen:];assert len(result)==len(data)
 assert result[:gfxpos]==data[:gfxpos] and result[gfxpos+gfxlen:]==data[gfxpos+gfxlen:]
 (ROOT/'LoginWidget.skills-fallback.gfx').write_bytes(patched);(ROOT/'LoginWidget.skills-fallback.swf').write_bytes(b'FWS'+patched[3:]);(ROOT/'UI_Login.skills-fallback.plain.upk').write_bytes(result);(ROOT/'LoginWidget.skills-fallback.abc').write_bytes(newabc)
 inverses=[]
 for row in tables:
  inv=bytearray(256)
  for enc,plain in enumerate(row):inv[plain]=enc
  inverses.append(bytes(inv))
 encrypted=crypto.decrypt(result,inverses);assert crypto.decrypt(encrypted,tables)==result
 (ROOT/'UI_Login.skills-fallback.encrypted.upk').write_bytes(encrypted)
 report={'revision':2,'status':'candidate-awaiting-shipping-test','avm2_backedge_rule':'Every emitted control-flow label is a real OP_label, including all backward branch targets.','original_plain_sha256':hashlib.sha256(data).hexdigest(),'candidate_plain_sha256':hashlib.sha256(result).hexdigest(),'candidate_encrypted_sha256':hashlib.sha256(encrypted).hexdigest(),'upk_bytes':len(data),'gfx_offset':gfxpos,'gfx_bytes':gfxlen,'abc_growth_bytes':growth,'metadata_old_bytes':metadata[3],'metadata_new_bytes':meta_size,'unchanged_outside_gfx':True,'gfx_uncompressed':True,'modified_method_ids':[1670,1671],'method_count_unchanged':len(verified.methods),'body_count_unchanged':len(verified.bodies),'class_count_unchanged':len(verified.classes),'skill_defaults':[{'class':i//4,'slot':i%4,'slotType':6,'iconName':icon,'skillID':skill} for i,(icon,skill) in enumerate(zip(icons,ids))],'original_encrypted_sha256':hashlib.sha256(original_encrypted).hexdigest(),'runtime_verified':False,'deployed':False}
 (ROOT/'resource-patch-report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps({k:v for k,v in report.items() if k not in ['skill_defaults']},indent=2))
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--input',type=Path,required=True)
 p.add_argument('--keys',type=Path,required=True)
 p.add_argument('--output-dir',type=Path,required=True)
 p.add_argument('--source-cpp',type=Path,default=REPO/'Client/client/UE3/Development/Src/MMOGame/Src/MMOUICreateRolePanel.cpp')
 run(p.parse_args())

