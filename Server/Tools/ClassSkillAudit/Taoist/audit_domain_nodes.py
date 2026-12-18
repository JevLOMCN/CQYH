"""Read native packed node labels/parameters; distinguish node IDs/functions."""
from pathlib import Path
import json,struct,hashlib
BASE=Path(__file__).resolve().parent;path=Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting/modifier_tree.mdf');raw=path.read_bytes();tag,version,count=struct.unpack_from('<IIi',raw);assert (tag,version)==(0x46434b4d,4)
selected=[];aura_ids={str(n) for n in range(30220,30237)}
for ident in range(count):
    off=12+ident*3236;kind,parent,yes,no,nxt,function=struct.unpack_from('<6i',raw,off)
    label=raw[off+24:off+152].split(b'\0')[0].decode('gb18030',errors='replace')
    params=[raw[off+156+j*1028:off+1180+j*1028].split(b'\0')[0].decode(errors='replace') for j in range(3)]
    if '3022' in label or any(value in aura_ids for value in params):selected.append({'node_id':ident,'kind':kind,'function_index':function,'label':label,'params':params,'parent':parent,'yes':yes,'no':no,'next':nxt})
result={'path':str(path),'sha256':hashlib.sha256(raw).hexdigest(),'count':count,'selected':selected,'note':'Label/constant matches only, not proof of reachability.3022 common effect now has C++ hooks despite zero root handlers; do not diagnose it from OnEquip alone.'}
(BASE/'audit/domain-native-nodes.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(selected,ensure_ascii=True))
