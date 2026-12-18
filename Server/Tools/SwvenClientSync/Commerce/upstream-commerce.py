from pathlib import Path
import re,sys,json,collections
sys.path.insert(0,r'D:\1.05\1.05CQYH\CQYH\Server\Tools\SwvenClientSync')
from capture_profile import reassemble
p=Path(__file__).parent;source=Path(r'D:\1.05\compat-audit-20261210\swven-login\dec08-fullflow/stream305.private.tsv');rows=[]
for line in source.read_text('ascii').splitlines():
 port,seq,h=line.split('\t')
 if port!='8701':rows.append((int(seq),bytes.fromhex(h.replace(':',''))))
wire=reassemble(rows);sizes={int(x):int(y)for x,y in re.findall(r'\[(\d+)\]=(-?\d+)',Path(r'D:\login-dotnet8\SwvenAdapter\Runtime\SwvenGameplayUpstreamProfile.cs').read_text())}
at=0;result=[];counts=collections.Counter()
while at<len(wire):
 op=int.from_bytes(wire[at:at+2],'little');n=sizes.get(op,0)
 if n<0:n=int.from_bytes(wire[at+2:at+4],'little')
 if n<2 or at+n>len(wire):raise ValueError(('No framing assumption',at,op,n))
 raw=wire[at:at+n];body=raw[:4]+bytes(x^129 for x in raw[4:]);counts[op]+=1
 if 599<=op<=621:
  row={'opcode':op,'length':n}
  if op in [614,615]:row['selector']=int.from_bytes(body[2:6],'little')
  result.append(row)
 at+=n
safe={'frames':sum(counts.values()),'bytes':at,'commerce':result};(p/'upstream-commerce-index.json').write_text(json.dumps(safe,indent=2));print(json.dumps(safe,indent=2))
