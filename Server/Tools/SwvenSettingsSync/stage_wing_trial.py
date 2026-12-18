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
client=table(cfg/'npc_green.txt','TemplateID')
native=table(src/'npc.txt','TemplateID')
patterns=table(cfg/'npc_pattern_green.txt','PatternID')
npcs=[];ps=[]
for i in range(5811,5820):
 k=str(i)
 p=patterns[k];assert p['Map']=='吉光幻境'
 ps.append(dict(p,Index='Wing.MirAct45_'+k,PackageFolder='NPC_Pattern',Exp='0',Soul='0'))
 n=dict(native['2832'],**client[k])
 n.update(PackageFolder='Boss_Mir',AIData=k,AIDataID=k,Pattern=k,AttackRange='1152',ExpRate='0',SoulRate='0',ReviveTime='0',CorpseTime='2000',RespawnTimeMin='0',RespawnTimeMax='0')
 npcs.append(n)
npcs.append(dict(native['6599'],**client['6598']))
stage('npc.txt','TemplateID',{},npcs)
stage('npc_pattern.txt','PatternID',{},ps)
stage('scene.txt','SceneID',{'129':{'CannotUseScroll':'1'}},[])
d=table(src/'dungeon.txt','SceneID')
stage('dungeon.txt','SceneID',{},[dict(d['227'],SceneID='129',MinLevel='40',MaxEnterCount='0')])

# Each family uses native targeted skills, one primary cast per wave.
skills=['4400','4401','4403','4404','4405','4407','4408','4411','4412']
base=table(src/'new_ai.txt','AIID')['2832']
ai=[]
for j,spell in enumerate(skills):
 ai.append(dict(base,AIDescription=npcs[j]['NameID'],AIID=str(5811+j),NormalSpell1=spell,
                NormalSpell1CDTime='2800',PreferDistance='640',ScanEnemyRange='1536',ChaseRange='2400'))
stage('new_ai.txt','AIID',{},ai)
casts={k:{'SpellCommonAttribute.OnCast':'105'} for k in skills}
for k in ('4403','4411'):
 casts[k]={'SpellCommonAttribute.OnCast':'0',**{'SpellCommonAttribute.OnExCast'+str(i):'105' for i in range(1,4)}}
stage('spell.txt','SpellCommonAttribute.ID',casts,[])
rules=Path(__file__).with_name('ws_wing_trial.txt')
(out/rules.name).write_bytes(rules.read_bytes())

