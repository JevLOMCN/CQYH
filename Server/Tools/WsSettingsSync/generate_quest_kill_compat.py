# Generate only lower, positive counts for matching monster slots. No player input.
import sys,hashlib
from pathlib import Path
def table(p):
 b=Path(p).read_bytes(); text=b.decode("utf-16" if b.startswith(b"\xff\xfe") else "utf-16-le")
 lines=text.splitlines();header=lines[0].split("\t");out={}
 for line in lines[3:]:
  row=dict(zip(header,line.split("\t")));k=row.get("QuestTempID","")
  if not k.isdigit() or int(k)<=0:continue
  k=int(k)
  def get(field):return tuple(int(row["CheckKillNpc.CheckKillNpc"+field+str(i)] or 0) for i in range(1,5))
  record=(get("New"),get("GroupId"),get("Cnt"))
  if k in out and out[k]!=record:raise ValueError(f"conflicting quest {k}")
  out[k]=record
 return out,hashlib.sha256(b).hexdigest()
client,ch=table(sys.argv[1]);server,sh=table(sys.argv[2])
def arr(row):return "{"+",".join(map(str,row))+"}"
lines=["// Released seven-class client quest.txt SHA256 "+ch,"// Server quest.txt SHA256 "+sh]
for k in sorted(set(client)&set(server)):
 ids,groups,counts=server[k];ci,cg,cc=client[k]
 if ids!=ci or groups!=cg or counts==cc:continue
 if any(a!=b and (not 0<b<a or not (ids[i] or groups[i])) for i,(a,b) in enumerate(zip(counts,cc))):continue
 lines.append("{"+str(k)+","+ ",".join(map(arr,[ids,groups,counts,cc]))+"},")
if len(lines)<=2:raise ValueError("No matching lower counts")
Path(sys.argv[3]).write_text("\n".join(lines)+"\n",encoding="ascii")
