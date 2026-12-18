"""Keep foreign talent attributes separate from the native catTotal array."""
from pathlib import Path
import json,sys
root=Path(sys.argv[1]);out=Path(sys.argv[2]);source=json.loads((root/'reference-buffs.json').read_text(encoding='utf-8'))
slots={16:0,68:1,85:2,86:3,87:4,88:5};lines=['// Attribute slots: HP, holy max, physical resistance, magical resistance, physical hit recovery, magical hit recovery.','inline constexpr Effect Effects[] = {'];count=0
for key,row in sorted(source.items(),key=lambda r:int(r[0])):
 r=row['definition'];values=[0]*6
 for a in r.get('属性增减',[]):
  attr=a['属性'];assert attr in slots,attr
  levels=[a.get(k,0) for k in ['零级','一级','二级','三级']];assert len(set(levels))==1,(key,levels)
  values[slots[attr]]+=levels[0]
 kind=r.get('Buff效果',0);assert kind in (0,4,8,256),(key,kind)
 count+=bool(r.get('属性增减'));lines.append('{'+','.join(map(str,[int(key),kind]))+',{'+','.join(map(str,values))+'}},')
lines.append('};');out.mkdir(parents=True,exist_ok=True);(out/'ws_talent_effect_data.inc').write_text('\n'.join(lines)+'\n',encoding='ascii')
print(json.dumps({'effects':len(source),'attribute_effects':count,'foreign_to_native_numeric_cast':False}))
