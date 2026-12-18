from pathlib import Path
import sys
def load(path):
    data=Path(path).read_bytes()
    lines=data.decode('utf16' if data.startswith(b'\xff\xfe') else 'utf-8-sig').splitlines()
    keys=lines[0].split('\t')
    result={}
    for line in lines[3:]:
        q=dict(zip(keys,line.split('\t')))
        if q.get('QuestType')!='0':continue
        key=int(q['QuestTempID'])
        if key in result:raise ValueError(key)
        result[key]=q
    return result
client,server=map(load,sys.argv[1:3])
# Follow required predecessors from the highest released chapter, not numeric order.
chain=[]
key=552
while key:
    if key in chain:raise ValueError('cycle')
    a,b=client[key],server[key]
    for field in ('PreQuestTempID1','PreQuestTempID2','MinLevelLimit','CheckLevel'):
        if a[field]!=b[field]:raise ValueError((key,field))
    chain.append(key)
    key=int(a['PreQuestTempID1'])
chain.reverse()
assert chain[0]==1441 and len(chain)==257
for prev,nxt in zip(chain,chain[1:]):
    siblings=[i for i,v in client.items() if v['PreQuestTempID1']==str(prev)]
    explicit=int(client[prev]['AutoStartNextID'])
    if len(siblings)>1 and explicit not in (0,nxt):raise ValueError(('branch',prev))
lines=['#pragma once','namespace cqyh::story {','inline constexpr int route[]={']
for i in range(0,len(chain),15):lines.append('    '+','.join(map(str,chain[i:i+15]))+',')
lines+=['};','}']
Path(sys.argv[3]).write_text('\n'.join(lines)+'\n',encoding='ascii')
print(len(chain),'story nodes, excluded branches:',sorted(set(client)-set(chain)))
