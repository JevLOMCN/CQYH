"""Read-only runtime check. Usage: audit_boss_fields.py <setting> <client-config> <report-dir> [probe-log-dir]."""
from pathlib import Path
import re, sys, collections
r=Path(__file__).resolve().parents[3]
s,cfg,dest=map(Path,sys.argv[1:4])
w=Path(sys.argv[4]) if len(sys.argv)>4 else None
dest.mkdir(exist_ok=True,parents=True)
def read(f):
 b=f.read_bytes();return b.decode('utf16' if b.startswith(b'\xff\xfe') else 'utf8').splitlines()

def table(f):
 a=read(f);return [dict(zip(a[0].split('\t'),l.split('\t'))) for l in a[3:] if l]
sys.path.insert(0,str(r/'Server/Tools/WorldServiceFix'))
from audit_world_services import scn
def spots(m):return scn(s.parent/f'scene/{m}/{m}.scn')
npc={int(a['TemplateID']):a for a in table(s/'npc.txt') if a['TemplateID'].isdigit()}
ai={a['AIID']:a for a in table(s/'new_ai.txt')}
def spells(f):
 a=read(f);return {int(x[2]):dict(zip(a[0].split('\t'),x)) for x in (l.split('\t') for l in a[3:]) if len(x)>2 and x[2].isdigit()}
sp=spells(s/'spell.txt');clsp=spells(cfg/'spell.txt')

groups=collections.defaultdict(set)
for l in read(s/'scene.txt')[3:]:
 a=l.split('\t')
 if not a[0].isdigit():continue
 m=a[3]
 if not (s.parent/f'scene/{m}/{m}.scn').exists():continue
 try: loc=spots(m)
 except AssertionError:
  print("Skipped unsupported scene",m);continue
 for v in loc:
  for i in v['templates']:groups[i].add(int(a[0]))
lua='\n'.join(read(s.parent/'script/activity/spawn_npc.lua'))
lua=re.sub(r'--[^\n]*','',lua)
for t,p in re.findall(r'closed\s*=\s*false,\s*npc\s*=\s*\{([^}]+)\}.*?pos\s*=\s*\{(.*?)\}\s*\}',lua,re.S):
 for i in re.findall(r'\d+',t):
  for j in re.findall(r'scene\s*=\s*(\d+)',p):groups[int(i)].add(int(j))
def rot(i):
 a=ai.get(npc[i]['AIData'],{})
 return [int(a[k]) for k in a if re.fullmatch('NormalSpell[1-4]',k) and a[k] and a[k]!='0']
boss=sorted(i for i,v in npc.items() if v['ActorType'] in ('5','6') and int(v['Quality'] or 0)>=7)
client={int(x['TemplateID']):x for x in table(cfg/'npc_green.txt') if x['TemplateID'].isdigit()}
boss=sorted(set(boss+[3358,5376]))

import csv
base=r/'Server/NewServer/src/gameworld/object'
code=(base/'ws_boss_fields.inc').read_text('utf8')
profiles={}
for names,vals in re.findall(r'((?:case \d+:\s*)+)return \{([^}]*)\}',code):
 for n in re.findall(r'\d+',names):profiles[int(n)]=vals.split(',')[1:]
allmodels={int(v.split('\t')[1]) for v in read(s/'missile.txt')[3:] if v.split('\t')[1].isdigit()}
refs={int(j) for j in re.findall(r'(?:field\(|cliff::Add\(n,cast,n,)(\d+)',code) if int(j)>0}
refs.update([59220,59221,59222,38941,38942,38943,40140,40400])
print('models',len(refs),'missing',refs-allmodels)
assert not refs-allmodels
maps={int(x[0]):x[2] for x in (l.split('\t') for l in read(s/'scene.txt')[3:]) if x[0].isdigit()}

keys=set()
for i in boss:
 if groups[i]:keys.update(rot(i))
keys.update(int(j) for l in profiles.values() for j in l)
keys.update(int(j) for j in re.findall(r'case (\d+):',code.split('void Prepare(')[-1].split('void Damage')[0]))
keys.update([3865,3841,6043,6044,59223,3887,3888,3882,3883,3874])
v=read(s/'spell_var.txt')
valid={int(z[0]) for z in (l.split('\t') for l in v[3:]) if z[0].isdigit() and z[1:3]==['0','0']}
print('keys',len(keys),'missing',sorted(keys-valid))

assert not keys-valid
assert not keys-sp.keys(),keys-sp.keys()
hits={}
for log in ['boss4','boss7','boss8']:
 if not w:break
 f=w/(log+'.log')
 if not f.exists(): continue
 actor={}
 for line in f.read_text('utf-8-sig',errors='replace').splitlines():
  m=re.match(r'prepare (\d+) \((\d+), (\d+)\)',line)
  if m:actor[m[2]]=int(m[1])
  m=re.match(r'incoming \((\d+), (\d+)\) -(\d+)',line)
  if m and m[1] in actor and not (log=='boss4' and int(m[2])==5928):
   i=actor[m[1]];hits.setdefault(i,set()).add(int(m[2]))
print('damage',hits)
actual=[i for i in boss if groups[i]]
print(len(actual),len(set().union(*(groups[i] for i in actual))),len(profiles.keys()&set(actual)))
extra={2788:'106 周常',2789:'106 周常',2968:'134 分身',**{j:'无相秘境' for j in [2806,2835,2840,2845,2856]},**{j:'129 青羽' for j in range(5811,5820)}}
with (dest/'首领与刷点核对.csv').open('w',encoding='utf-8-sig',newline='') as f:
 out=csv.writer(f);out.writerow(['模板','名称','地图编号及名称（含条件刷点）','配置技能','补充轮换','机制来源','本地实测造成伤害的技能（抽测，含前轮）'])
 for i in actual+sorted(extra):
  seq=rot(i)
  assert all(j in sp for j in seq+list(map(int,profiles.get(i,[])))),i
  if i in actual:assert seq,i
  area=' / '.join(f'{j} {maps.get(j,"")}' for j in sorted(groups[i])) or extra.get(i)
  src='区域战斗扩展' if i in profiles else '龙耀崖与远古禁域' if i in [2520,2542,2750,2751,2752,2753,3361,3381,3382] else '副本或活动' if i in extra or i in [2641,2642,2681,2682] else '原有技能或脚本'
  out.writerow([i,client.get(i,npc[i])['NameID'],area,' '.join(map(str,seq)),' '.join(profiles.get(i,[])),src,' '.join(map(str,sorted(hits.get(i,[]))))])
