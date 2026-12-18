from pathlib import Path
import csv,json,struct,hashlib
from mdf_constants_validation import validate_generated_nodes
a=Path(__file__).parent;p=a/'native-candidate'/'commonconfig'/'setting';checks=0
for name in ['aura.txt','spell.txt','spell_var.txt','spell_progress.txt']:
 raw=(p/name).read_bytes();text=raw.decode('utf16'if raw[:2]==b'\xff\xfe'else'utf-8-sig');lines=text.splitlines();h=lines[0].split('\t')
 for i,line in enumerate(lines[1:],2):
  assert len(line.split('\t'))==len(h),(name,i,len(line.split('\t')),len(h));checks+=1
 rows=list(csv.DictReader(text.splitlines(),delimiter='\t'))
 if name=='aura.txt':
  for r in rows:
   if r['TemplateID'].isdigit():assert 0<=int(r['Type'])<54;checks+=1
 if name=='spell.txt':
  for r in rows:
   if r['SpellCommonAttribute.ID']in ['27128','27133','27136']:
    assert r['SpellCommonAttribute.OnCast']=='0'and r['SpellCommonAttribute.SelfCoolDown']=='120000';checks+=1
raw=(p/'modifier_tree.mdf').read_bytes();tag,v,n=struct.unpack_from('<IIi',raw);assert len(raw)==12+n*3236
native_nodes=validate_generated_nodes(raw,n-4)
for i in range(n-4,n):
 kind,parent,yes,no,next,key=struct.unpack_from('<6i',raw,12+i*3236);assert kind==0 and key in[2,71,84]and all(0<=x<n for x in[parent,yes,no,next]);checks+=1
q=json.loads((a/'catalog-audit.json').read_text());assert q['activation_items']==96 and q['coutures']==15;checks+=2
report={'checks':checks,'generated_constant_nodes':native_nodes,'runtime_modified':False,'gui_verified':False,'files':{f.name:hashlib.sha256(f.read_bytes()).hexdigest()for f in p.iterdir()if f.is_file()}}
(a/'candidate-checks.json').write_text(json.dumps(report,indent=2),encoding='utf8');print(checks,'candidate schema/data checks passed')
