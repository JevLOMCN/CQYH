"""Append-only isolated candidate; may be rerun by root against the final baseline."""
from pathlib import Path
import csv,io,struct,hashlib,json,shutil,sys
from mdf_constants_validation import validate_generated_nodes
base=Path(sys.argv[1])if len(sys.argv)>1 else Path(r'D:\1.05\releases\ws-release-20261201-v2\runtime\bin\commonconfig\setting')
dest=Path(sys.argv[2])if len(sys.argv)>2 else Path(__file__).parent/'native-candidate'/'commonconfig'/'setting'
client=Path(r'D:\1.05\compat-audit-20261211\swven-settings-full\client-export\config');dest.mkdir(parents=True,exist_ok=True)
report={}
def rows(p):return list(csv.DictReader(p.open(encoding='utf16'if p.read_bytes()[:2]in[b'\xff\xfe',b'\xfe\xff']else'utf-8-sig',newline=''),delimiter='\t'))
def append(name,extra):
 p=base/name;b=p.read_bytes();enc='utf-16-le'if b.startswith(b'\xff\xfe')else'utf-8';h=next(csv.reader(io.StringIO(b.decode('utf16'if enc=='utf-16-le'else'utf-8-sig')),delimiter='\t'));out=[]
 for r in extra:
  assert all(k in h for k in r),set(r)-set(h)
  out.append('\t'.join(str(r.get(k,'0')).replace('\r',' ').replace('\n',' ').replace('\t',' ')for k in h)+'\r\n')
 suffix=(''if b.decode('utf16'if enc=='utf-16-le'else'utf-8-sig').endswith(('\r','\n'))else'\r\n')+''.join(out);result=b+suffix.encode(enc);(dest/name).write_bytes(result)
 report[name]={'baseline_sha256':hashlib.sha256(b).hexdigest(),'sha256':hashlib.sha256(result).hexdigest(),'appended_rows':len(extra),'original_bytes_preserved':result.startswith(b)}
 return h
def replace_or_append(name,key,extra):
 p=base/name;raw=p.read_bytes();enc='utf16'if raw[:2]in[b'\xff\xfe',b'\xfe\xff']else'utf-8-sig';text=raw.decode(enc);lines=text.splitlines(keepends=True);header=lines[0].rstrip('\r\n').split('\t');column=header.index(key);pending={r[key]:r for r in extra};changed=0;result=[]
 for line in lines:
  cells=line.rstrip('\r\n').split('\t')
  if len(cells)==len(header)and cells[column]in pending:
   row=pending.pop(cells[column]);cells=[str(row.get(k,cells[i])).replace('\r',' ').replace('\n',' ').replace('\t',' ')for i,k in enumerate(header)];line='\t'.join(cells)+'\r\n';changed+=1
  result.append(line)
 for row in pending.values():result.append('\t'.join(str(row.get(k,'0'))for k in header)+'\r\n')
 out=''.join(result).encode('utf-16'if enc=='utf16'else'utf-8');(dest/name).write_bytes(out);report[name]={'baseline_sha256':hashlib.sha256(raw).hexdigest(),'sha256':hashlib.sha256(out).hexdigest(),'changed_rows':changed,'appended_rows':len(pending),'target_ids':[r[key]for r in extra]}
raw=(base/'modifier_tree.mdf').read_bytes();tag,version,count=struct.unpack_from('<IIi',raw);stride=3236;assert tag==0x46434b4d and version==4 and len(raw)==12+count*stride
nodes=[]
def node(key,a=0,b=0,c=0,next=0):
 ident=count+len(nodes);buf=bytearray(stride);struct.pack_into('<6i',buf,0,0,0,0,0,next,key);buf[24:24+len(b'swven_wing_status')]=b'swven_wing_status'
 # MODIFIER_PARAM_NEW is {int32 nXType; char szParam[1024]}, not
 # {int32 literal; ...}. The real loader evaluates literal text only when
 # nXType==mxtUseNone. Never store an attribute/value in nXType.
 for j,v in enumerate([a,b,c]):
  at=152+1028*j;struct.pack_into('<i',buf,at,0);value=str(v).encode('ascii');buf[at+4:at+4+len(value)]=value
 nodes.append(buf);return ident
walk=node(2,18,10000,next=count+1);node(2,19,10000,next=count+2);node(71)
freeze=node(84)
mdf=bytearray(raw);struct.pack_into('<i',mdf,8,count+len(nodes));mdf+=b''.join(nodes);validated=validate_generated_nodes(mdf,count);(dest/'modifier_tree.mdf').write_bytes(mdf)
report['modifier_tree.mdf']={'baseline_sha256':hashlib.sha256(raw).hexdigest(),'sha256':hashlib.sha256(mdf).hexdigest(),'base_count':count,'appended_nodes':len(nodes),'original_node_bytes_preserved':mdf[12:12+count*stride]==raw[12:],'generated_constant_nodes_validated':validated}
aura_ids={2576,2577,2578,2579,27100,27110,27120,27121,27122,27125,27128,27130,27133,27135,27137,27140,44000,44004}
old={int(r['TemplateID'])for r in rows(base/'aura.txt')if r['TemplateID'].isdigit()};assert not old&aura_ids,old&aura_ids
au=[]
for r in rows(client/'aura.txt'):
 if not r['TemplateID'].isdigit()or int(r['TemplateID'])not in aura_ids:continue
 r={k:v for k,v in r.items()if k in rows(base/'aura.txt')[0]};ident=int(r['TemplateID']);r.update(PackageFolder='SkillBuff',TimeCover='1',StackResetTime='1',StackSameIdSameCaster='1',StackSameTypeSameCaster='3',StackSameGroupSameCaster='3',StackSameIdDiffCaster='3',StackSameTypeDiffCaster='3',StackSameGroupDiffCaster='3',SaveToDB='1',RemoveWhenDead='1',CanDispel='1',OnAppendID=str(walk if ident==2576 else freeze if ident==2577 else 0))
 # Duration and remaining shield/feathers use normal Aura DB nX fields.
 if ident==27128:r.update(Eternal='0',Duration='10000',Interval='10000')
 if ident in[2576,2577]:r['Type']='16'if ident==2576 else'18'
 au.append(r)
assert {int(r['TemplateID'])for r in au}==aura_ids
append('aura.txt',au)
active={27128,27133,27136}
native_fields=set(rows(base/'spell.txt')[0]);sp=[]
for r in rows(client/'spell.txt'):
 if not r['SpellCommonAttribute.ID'].isdigit()or int(r['SpellCommonAttribute.ID'])not in active:continue
 r={k:v for k,v in r.items()if k in native_fields}
 for k in list(r):
  if k.startswith('SpellCommonAttribute.')and(k.split('.')[-1].startswith(('On','Before','After'))or k.endswith('Node')):r[k]='0'
 # Native GS supports active cast 1 / instant preparation 2 for this wing.
 if r['SpellCommonAttribute.ID']=='27136':
  r['SpellCommonAttribute.CastType']='1'
  r['SpellCommonAttribute.PrepareType']='2'
 # ApplyAllClass=1 in current client; native class bits cover seven classes.
 r['SpellCommonAttribute.Class']='127';sp.append(r)
assert len(sp)==3;replace_or_append('spell.txt','SpellCommonAttribute.ID',sp)
var=[r for r in rows(client/'spell_var.txt')if r['ID'].isdigit()and int(r['ID'])in active and r['Level']=='0'and r['RuneSlotID']=='0'];assert len(var)==3
replace_or_append('spell_var.txt','ID',[{k:v for k,v in r.items()if k in rows(base/'spell_var.txt')[0]}for r in var])
replace_or_append('spell_progress.txt','SpellID',[{'SpellID':str(i),'Level':'0','ConsumePts':'0','RequireLevel':'0','RequireItem':'0','RequireItemCount':'0','Pow':'0'}for i in sorted(active)])
shutil.copy2(Path(r'D:\1.05\1.05CQYH\CQYH\Server\Tools\SwvenClientSync\Appearance\wing_skill_defaults.txt'),dest/'wing_skill_defaults.txt')
(dest.parent.parent/'candidate-sha256.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print(json.dumps({k:v.get('appended_rows',v.get('appended_nodes'))for k,v in report.items()}))
