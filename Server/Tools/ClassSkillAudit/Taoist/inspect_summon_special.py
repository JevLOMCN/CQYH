"""Read native spell/aura graphs for summon inscription event review."""
from pathlib import Path
import json,struct,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from native_config import read_table
S=Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting');blob=(S/'modifier_tree.mdf').read_bytes()
def graph(root):
    result=[];todo=[root];seen=set()
    while todo:
        ident=todo.pop()
        if not ident or ident in seen:continue
        seen.add(ident);off=12+ident*3236;v=struct.unpack_from('<6i',blob,off)
        params=[blob[off+156+j*1028:off+1180+j*1028].split(b'\0')[0].decode(errors='replace') for j in range(3)]
        result.append({'node':ident,'kind':v[0],'function':v[5],'params':params,'yes':v[2],'no':v[3],'next':v[4]});todo.extend(v[2:5])
    return result
result={}
for name,key,ids in [('spell.txt','SpellCommonAttribute.ID',{'6049','6055','60550','6056','6051','6057','6058','6059','6060','6061','3008','60570','60571','60572','60580','60581'}),('aura.txt','TemplateID',{'60490','60560','60630','60631','60570','60571','60572','60573','60574'})]:
    h,rs,e=read_table(S/name);out=[]
    for r in rs:
        d=dict(zip(h,r))
        if d.get(key) not in ids:continue
        entry={k:v for k,v in d.items() if v and v!='0'};entry['graphs']={}
        for k,v in d.items():
            bare=k.removeprefix('SpellCommonAttribute.')
            if (bare.startswith('On') or bare in ('BeforeEffect','AfterEffect','BeforeRoll','AfterRoll','CasterCheckNode','TargetCheckNode')) and v.isdecimal() and int(v):entry['graphs'][bare]=graph(int(v))
        out.append(entry)
    result[name]=out
result['event1012']=graph(1012)
(BASE/'audit/summon-special.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps(result['event1012'],ensure_ascii=True))
