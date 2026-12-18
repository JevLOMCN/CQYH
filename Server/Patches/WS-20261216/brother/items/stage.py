from pathlib import Path
import csv,sys
home=Path(__file__).resolve().parent
cfg=Path('D:/1.05/compat-audit-20261211/swven-settings-full/full-resource-export/config')
cl=Path('D:/1.05/compat-audit-20261215/startup/item.txt')
def decode(f):
 b=f.read_bytes()
 enc='utf-16' if b.startswith(b'\xff\xfe') else 'utf-8-sig'
 return b.decode(enc),enc
def read(f):return list(csv.DictReader(decode(f)[0].splitlines(),delimiter='\t'))
q=next(x for x in read(cl) if x['ID']=='80014')
assert q['SelfCoolDown']=='500' and q['Script']=='AddBrotherHood' and '100' in q['Description']
q['Script']='' # C++ hook; never invoke a second Lua award
base=Path(sys.argv[1]) if len(sys.argv)>1 else home.parents[1]/'isles/runtime/bin/commonconfig/setting/item.txt'
data,enc=decode(base)
h=data.splitlines()[0].split('\t')
if any(l.startswith('80014\t') for l in data.splitlines()):
 assert any(l.startswith('80014\t情谊酒\t') for l in data.splitlines())
else:
 seed=next(l.split('\t') for l in data.splitlines() if l.startswith('720\t'))
 row='\t'.join(q.get(k,v) for k,v in zip(h,seed,strict=True))
 assert len(row.split('\t'))==len(h)
 data=data.rstrip('\r\n')+'\r\n'+row+'\r\n'
(home/'item.txt').write_bytes(data.encode(enc))
rows=read(cfg/'brother_command.txt')[2:]
assert len(rows)==15
spec=[]
for r in rows:
 i=int(r['id']);grade=int(r['quality'])
 assert (i-1)*5+grade==len(spec)
 materials='21001,21002,21003,21004,21005,21006,21007:'
 make=10 if i==2 else 100
 frag=10 if i==2 else 1000
 if grade==0:assert r['make_consume']==materials+str(make)+';110011:'+str(frag)+';'+str(22000+i)+':1'
 if grade<4:assert r['upgrade_consume']==materials+'300;110006,110007,110008,110009,110010,110013,110014:20;110011:2000;'+str(22000+i)+':1'
 stone=int(r['repair_consume'].split(':')[1])
 assert r['repair_consume'].startswith('22004:')
 ns=[int(r[k] or 0)for k in ['skill_id','skill_count','skill_cd','friendship_required','mimimum_member_count','make_cost','repair_cost','upgrade_cost']]
 spec.append('    {'+', '.join(map(str,[*ns,stone,make,frag]))+'},')
(home/'ws_brother_costs.inc').write_text('\n'.join(spec)+'\n',encoding='ascii')
print('wine',q['ID'],'source',base,'flags',len(spec))

