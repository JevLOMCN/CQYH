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
patterns=table(cfg/'npc_pattern_green.txt','PatternID')
# Primary always lives in slot 1. BT checks 4 -> 1 and rolls after setting CD.
rot={
5376:[5933,5934],5705:[3583,3584,3585],350:[6523,6519,6520,6521],5706:[6523,6519,6520,6521],2430:[5166],
2433:[3583,3584,3585],5634:[3552],3359:[3973,3868],3379:[3973,3868],
5637:[5500,5507,5504,5506],5273:[5887,5926,5927,5931],
5283:[5889,5916,5917],5657:[3821,3822,3823,3825],
2708:[3842,3839,3837],5751:[3867,3859,3858],5761:[3876,3879,3881,3880],
5841:[4751,4752,4753,4755],5842:[4791,4792,4793,4795],
2791:[4320,4323,4324,4325],2967:[4346,4347,4348],2968:[4356,4357,4358],
2788:[4021,4022],2789:[4040,4041],2768:[4011,4012],
959:[3874],2721:[3882,3888],2722:[3883,3887],
}
add=[];changes={};updates={};new=[];ps=[]
for i,seq in rot.items():
 k=str(i)
 if i in (959,2721,2722):
  assert k not in mob
  m=dict(mob['2535'],**client[k])
  m.update(PackageFolder='Mst_Mir',AIData=k,AIDataID=k,Pattern=k,ForceID='56',ExpRate='0',SoulRate='0',CorpseTime='1000',ReviveTime='0',RespawnTimeMin='0',RespawnTimeMax='0',AttackRange='768' if i==2722 else '256')
  new.append(m)
  ps.append(dict(patterns[k],Index='BossSummon.'+k,PackageFolder='NPC_Pattern',Exp='0',Soul='0'))
 else:
  updates[k]=dict(AIData=k)
 b=ais.get(k,ais['2832']).copy()
 b.update(AIID=k,AIDescription=client.get(k,mob.get(k))['NameID'])
 for j in range(1,5):
  z=str(seq[j-1]) if j<=len(seq) else '0'
  assert z=='0' or z in spells,z
  b.update({f'NormalSpell{j}':z,f'NormalSpell{j}Chance':str(0 if z=='0' else 10000 if j==1 else 3800),
            f'NormalSpell{j}CDTime':str(0 if z=='0' else 2400 if j==1 else 8000 if j==2 else 12000),f'SelfHpPercent{j}':str(0 if z=='0' else 10000)})
 if i==5751:b.update(WalkSpeed='0',RunSpeed='0',WanderRange='0',WanderInterval='0')
 if k not in ais:
  dist=int(spells[str(seq[0])]['SpellCommonAttribute.MaxDistance'])
  b.update(PreferDistance=str(min(768,max(dist,128))),ChaseThreshold=str(min(768,max(dist,128))))
  add.append(b)
 else:changes[k]={u:v for u,v in b.items() if ais[k][u]!=v}
for k in ('9288','9289'):
 updates[k]={col:client[k][col] for col in ('NameID','DisplayName','Level','ActorType','AvatarTemplate')}
 changes[k]={'AIDescription':client[k]['NameID'],'LiveTime':'12000'}
stage('npc.txt','TemplateID',updates,new)
stage('npc_pattern.txt','PatternID',{},ps)
stage('new_ai.txt','AIID',changes,add)
info=table(cfg/'aura.txt','TemplateID')
base=table(src/'aura.txt','TemplateID')
added=[]
for k in '65180 65181 38400 38580 47530 47540 47560 47910 47950 38810 43570'.split():
 assert k not in base
 b=base['2596'].copy()
 for col in 'Index TemplateID Group BuffName Category Duration Interval DisplayValue MaxStackCount Delay'.split():
  if col in b and info[k].get(col):b[col]=info[k][col]
 added.append(b)
stage('aura.txt','TemplateID',{},added)
print(len(updates),len(new),len(changes),len(add),len(added))
# Build the missing monster templates at constant level 0, without skill costs or player learn entries.
levels=rows(src/'spell_var.txt')
client_spells=table(cfg/'spell.txt','SpellCommonAttribute.ID')
missing=[]
for k in '3710 3712 3769 5672 5790 5843 5844 5845 5892 5911 5914 5921 5930'.split():
 assert k in spells and k in client_spells
 assert not any(a['ID']==k for a in levels)
 missing.append(dict(ID=k,RuneSlotID='0',Level='0',SpellName=client_spells[k].get('ClientCommonAttribute.AbilityName',k)))
stage('spell_var.txt','ID',{},missing)
