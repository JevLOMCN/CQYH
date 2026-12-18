"""Generate an isolated native policy table from the audited reference data."""
from pathlib import Path
import sys,json,re,hashlib
root=Path(sys.argv[1]);out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
t=json.loads((root/'talents-seven-classes.json').read_text(encoding='utf-8'));c=json.loads((root/'talent-conditions.json').read_text(encoding='utf-8'))
classes=['clsWarrior','clsMage','clsRogue','clsArcher','clsTaoist','clsSpear','clsSorcerer']
header=Path(__file__).resolve().parents[3]/'Server/Common/define/attribute_def.h'
text=header.read_text(encoding='utf-8-sig');enum=text[text.index('catInvalid'):text.index('catTotal')];enum=re.sub(r'//[^\n]*','',enum)
ids={};value=-1
for item in enum.split(','):
 item=item.strip()
 if not item:continue
 match=re.fullmatch(r'(cat\w+)(?:\s*=\s*(\w+))?',item);assert match,item
 name,assigned=match.groups();value=(ids[assigned] if assigned in ids else int(assigned)) if assigned else value+1;ids[name]=value
assert ids['catMaxHp']==16 and ids['catMaxMagAtk']==9
lines=['// Generated from audited reference; regenerate with generate_cpp_data.py.','inline constexpr Definition Definitions[7][6] = {']
for cls in classes:
 lines.append('{')
 for slot in map(str,range(30,56,5)):
  row=t[slot][cls];curves=[]
  for attr,values in row['attributes'].items():assert attr in ids,attr;curves.append('{'+str(ids[attr])+',{'+','.join(map(str,values))+'}}')
  assert len(curves)==2
  seals=['{'+','.join(str(s[k]) for k in ('level','buff','power'))+'}' for s in row['seals']]
  lines.append('{{'+','.join(curves)+'},{'+','.join(seals)+'}},')
 lines.append('},')
lines+=['};','inline constexpr Cost Costs[6][30] = {']
for slot in map(str,range(30,56,5)):
 lines.append('{{0,0,0,0,0},'+','.join('{'+','.join(str(c[slot][str(i)][key]) for key in ('experience','inject_item','inject_count','breakthrough_item','breakthrough_count'))+'}' for i in range(1,30))+'},')
lines+=['};']
data='\n'.join(lines)+'\n';(out/'ws_talent_data.inc').write_text(data,encoding='ascii')
print(json.dumps({'rows':42,'source_attributes':len(ids),'sha256':hashlib.sha256(data.encode()).hexdigest()}))
