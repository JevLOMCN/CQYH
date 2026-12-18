from pathlib import Path
import sys,json,collections,hashlib,struct
sys.path.insert(0,'D:/1.05/1.05CQYH/CQYH/Server/Tools/SwvenClientSync');from capture_profile import reassemble,login_profile,split_server
source=Path('D:/1.05/compat-audit-20261210/swven-login/dec08-fullflow/stream305.private.tsv');parts=[]
for line in source.read_text(encoding='ascii').splitlines():
 port,seq,hexdata=line.split('\t')
 if port=='8701':parts.append((int(seq),bytes.fromhex(hexdata.replace(':',''))))
server=reassemble(parts);sizes,_,_=login_profile(server);frames=split_server(server,sizes)
result={'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'stream_bytes':len(server),'total_frames':len(frames),'resync_bytes':0,'drops':{}}
for op in [152,153]:
 rows=[x for x in frames if x['opcode']==op];result['drops'][op]={'count':len(rows),'lengths':dict(collections.Counter(x['length'] for x in rows)),'first_offsets':[x['offset'] for x in rows[:8]]}
 if op==153:
  samples=[];hints=collections.Counter()
  for x in rows:
   raw=server[x['offset']:x['offset']+x['length']];clear=raw[:4]+bytes(v^129 for v in raw[4:]);count=struct.unpack_from('<I',clear,5)[0];assert len(clear)==9+22*count
   for i in range(count):
    oid,px,py,pz,item,quantity,hint=struct.unpack_from('<IHHHiiI',clear,9+22*i);hints[hint]+=1
    if len(samples)<8:samples.append({'drop_id':hex(oid),'xyz':[px,py,pz],'template':item,'count':quantity,'tail_dword':hint})
  result['drops'][op]['tail_dword_counts']=dict(hints);result['drops'][op]['public_drop_samples']=samples
Path(__file__).with_name('DEC08_DROP_METADATA.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8');print(json.dumps(result))
