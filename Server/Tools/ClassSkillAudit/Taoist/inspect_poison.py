"""Capture actual native poison graph IDs; never infer functions from IDs."""
from pathlib import Path
import hashlib,json,struct,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from native_config import read_table
S=Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting')
blob=(S/'modifier_tree.mdf').read_bytes()
def graph(root):
    result=[];todo=[root];seen=set()
    while todo:
        ident=todo.pop()
        if not ident or ident in seen:continue
        seen.add(ident);offset=12+ident*3236;v=struct.unpack_from('<6i',blob,offset)
        params=[blob[offset+156+j*1028:offset+1180+j*1028].split(b'\0')[0].decode(errors='replace') for j in range(3)]
        result.append({'node':ident,'kind':v[0],'function':v[5],'params':params,'yes':v[2],'no':v[3],'next':v[4]});todo.extend(v[2:5])
    return result
h,rs,e=read_table(S/'spell.txt');pre='SpellCommonAttribute.';spells=[]
for row in rs:
    d=dict(zip(h,row))
    if d.get(pre+'ID') not in ('3004','3400','34000','34001','31040'):continue
    entry={k.removeprefix(pre):d.get(pre+k) for k in ('ID','RuneSlotID','LockType','TargetObjectType','TargetRelationship','OnLearn','OnCast','OnExCast1','BeforeEffect','ExCastTime1','CasterCheckNode')}
    entry['graphs']={k:graph(int(d[pre+k])) for k in ('OnLearn','OnCast','OnExCast1','BeforeEffect') if d.get(pre+k,'0')!='0'};spells.append(entry)
out={'hashes':{n:hashlib.sha256((S/n).read_bytes()).hexdigest() for n in ('spell.txt','modifier_tree.mdf','aura.txt')},'spells':spells}
(BASE/'audit/poison-current.json').write_text(json.dumps(out,indent=2),encoding='utf-8')
print(json.dumps([x for x in spells if x['ID'] in ('34000','34001')],ensure_ascii=True))
