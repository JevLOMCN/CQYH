from pathlib import Path
import sys,hashlib,re
src,dst,client=map(Path,sys.argv[1:4])
dst.mkdir(parents=True,exist_ok=True)
def read(p):
 b=p.read_bytes()
 return b.decode('utf16' if b[:2]==b'\xff\xfe' else 'utf-8-sig').splitlines()
cl=read(client)
byid={x.split('\t')[0]:dict(zip(cl[0].split('\t'),x.split('\t'))) for x in cl[2:]}
lines=read(src/'quest.txt')
h=lines[0].split('\t')
ids={'1568':6798,'1673':6772,'1898':6776,'2039':6493}
seen=set()
for j in range(3,len(lines)):
 row=lines[j].split('\t')
 if len(row)<4:continue
 k=row[2]
 if k not in byid:continue
 c=byid[k]
 for col in ['StartNPCNew','FinishNpcNew']:
  if c[col] not in ('0','',row[h.index(col)]) and k not in ids:raise ValueError((k,col,'new mismatch requires review'))
 if k not in ids:continue
 assert c['StartNPCNew']==('6493' if k=='2039' else '6796') and int(c['FinishNpcNew'])==ids[k] and k not in seen
 seen.add(k)
 for col in ('QuestName','StartNPCNew','FinishNpcNew','QuestLevel','PreQuestTempID1','PreQuestTempID2','QuestDescript','QuestCompletedDescript','PreSubmitQuestDialog','AcceptQuestDesc','AcceptQuestDialog','CompleteQuestDialog'):
  row[h.index(col)]=c[col]
 row[h.index('StartNPCMap')]='147'
 lines[j]='\t'.join(row)
assert seen==ids.keys()
q=dst/'quest.txt'
q.write_bytes(('\r\n'.join(lines)+'\r\n').encode('utf16'))
digest=hashlib.sha256(q.read_bytes()).hexdigest().upper()
for name,pos in [('ws_quest_teleports',3),('ws_quest_locations',3),('ws_quest_navigation',5)]:
 f=name+'.txt';l=read(src/f);patched=set()
 for j,line in enumerate(l):
  if line.startswith('# ServerQuestSha256='):l[j]='# ServerQuestSha256='+digest
  a=line.split(' ')
  if a[0] not in ids:continue
  patched.add(a[0])
  a[pos:pos+2]=[str(ids[a[0]]),'147']
  if pos==5 or name.endswith('locations'):a[pos+2:pos+5]=['0']*3
  l[j]=' '.join(a)
 assert {'1568','1673','1898'}<=patched
 (dst/f).write_bytes(('\r\n'.join(l)+'\r\n').encode())
print('checked client/server NPC bindings',len(byid),'updated',sorted(seen),digest)
