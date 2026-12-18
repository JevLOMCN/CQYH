from pathlib import Path
import sys
src,cfg,out=map(Path,sys.argv[1:])
out.mkdir(exist_ok=True,parents=True)
def lines(f):
 raw=f.read_bytes()
 return raw.decode('utf16' if raw.startswith(b'\xff\xfe') else 'utf-8-sig').splitlines()
def rows(f):
 ls=lines(f)
 return [dict(zip(ls[0].split('\t'),l.split('\t'))) for l in ls[1:] if l]
def stage(name,key,replace,new):
 f=src/name
 raw=f.read_bytes()
 enc='utf16' if raw.startswith(b'\xff\xfe') else 'utf-8-sig' if raw.startswith(b'\xef\xbb\xbf') else 'utf8'
 text=raw.decode(enc)
 nl='\r\n' if '\r\n' in text else '\n'
 ls=text.splitlines()
 keys=ls[0].split('\t')
 k=keys.index(key)
 assert all(sum(l.split('\t')[k:k+1]==[i] for l in ls)==1 for i in replace)
 for j,l in enumerate(ls):
  a=l.split('\t')
  if len(a)>k and a[k] in replace:
   for field,value in replace[a[k]].items():a[keys.index(field)]=value
   ls[j]='\t'.join(a)
 for row in new:
  assert not any(l.split('\t')[k:k+1]==[row[key]] for l in ls),row[key]
  ls.append('\t'.join(row.get(i,'') for i in keys))
 (out/name).write_bytes((nl.join(ls)+nl).encode(enc))
def table(f,k):return {a[k]:a for a in rows(f) if k in a}
assert src.resolve()!=out.resolve()

mob=table(src/'npc.txt','TemplateID')
ais=table(src/'new_ai.txt','AIID')
spells=table(src/'spell.txt','SpellCommonAttribute.ID')
client=table(cfg/'npc_green.txt','TemplateID')
# Source lists put specials first. Native selector scans 4 down to 1.
rot={
2531:[3930,3929],2532:[3932],2533:[3931],2534:[3933,3934],2535:[3938,3937,3936,3935],
2536:[3939],2537:[3940],2538:[3949],2539:[3942,3941],2540:[3943],2541:[3943],
2543:[3948,3947],2544:[3944],2545:[3946,3945],2546:[3948,3947],2547:[3946,3945],
2553:[3940],2554:[3949],2571:[39500],2572:[39500],
2573:[3986],2574:[3987],2575:[3988],2577:[3948,3947],2578:[3946,3945],2579:[3948,3947],2580:[3946,3945],
2581:[3942,3941],2582:[3940],2583:[3990],2584:[3990],2585:[3995,3994],2586:[3989],2587:[3993],2588:[3992],2589:[3992],
2590:[3997,3996],2591:[4115],2592:[3991],2593:[3991],2594:[3942,3941],2595:[3995,3994],2596:[3997,3996],
2731:[4119,4118,4117,4116],2732:[4119,4118,4117,4116],2734:[3939],2735:[3989],2736:[3992],
2750:[3978],2751:[3977,3976,3975,3974],2752:[3983,3982,3981],2753:[3999,3976,3978,3981],
3361:[4118,4117,4116],3381:[4118,4117,4116],3382:[4119,4117,4116]}
updates={};new=[]
for i,skills in rot.items():
 k=str(i);assert k not in ais and k in mob and k in client
 b=ais['2832'].copy()
 dist=int(spells[str(skills[-1])]['SpellCommonAttribute.MaxDistance'])
 ideal=min(max(dist,128),640)
 b.update(AIID=k,AIDescription=client[k]['NameID'],PreferDistance=str(ideal),ChaseThreshold=str(ideal),ScanEnemyRange='1024',ChaseRange='2500')
 if i in (2571,2572):b.update(WalkSpeed='0',RunSpeed='0',ChaseRange='640',ScanEnemyRange='640')
 for j,v in enumerate(reversed(skills),1):
  assert str(v) in spells and j<=4
  last=j==1
  b.update({f'NormalSpell{j}':str(v),f'NormalSpell{j}Chance':str(10000 if last else 4000),
    f'NormalSpell{j}CDTime':str(2600 if last else 12000 if v in (3933,3942,3976,3997) else 8000),f'SelfHpPercent{j}':'10000'})
 new.append(b)
 updates[k]=dict(AIData=k,AttackRange=str(ideal))
updates['2525']=dict(AIData='9700',AIDataID='0',ExpRate='0',SoulRate='0',RespawnTimeMin='0',RespawnTimeMax='0')
stage('npc.txt','TemplateID',updates,[])
boss={}
for key in ('2520','2542','2730'):
 b=ais[key]
 values=[(b['NormalSpell'+str(j)], b['NormalSpell'+str(j)+'Chance'], b['NormalSpell'+str(j)+'CDTime']) for j in range(1,5) if b['NormalSpell'+str(j)] not in ('','0')]
 values.sort(key=lambda v: int(v[1]),reverse=True)
 boss[key]={f'NormalSpell{j}{suffix}':v for j,t in enumerate(values,1) for suffix,v in zip(('', 'Chance','CDTime'),t)}
stage('new_ai.txt','AIID',boss,new)
auras=table(src/'aura.txt','TemplateID')
info=table(cfg/'aura.txt','TemplateID')
added=[]
for id in ('38910','38930','38960','38961','38962','39330','39380','39460'):
 if id in auras:continue
 a=info[id]
 row=auras['2596'].copy()
 for key in ('Index','TemplateID','Group','BuffName','Category','Duration','Interval','DisplayValue'):
  if key in row and a.get(key):row[key]=a[key]
 if id=='39460':row.update(Interval='2000',Delay='1000')
 added.append(row)
stage('aura.txt','TemplateID',{},added)
print('profiles',len(new),'auras',len(added))
