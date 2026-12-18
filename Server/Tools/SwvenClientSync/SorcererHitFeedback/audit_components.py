from pathlib import Path
import json,struct,collections,sys
ROOT=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parent/'assets'
struct_arrays={'SpellComponentList','CastComponentList','OverrideComponentList','OverrideSpellComponentList','OverrideCastComponentList','HitGroupInfo','ActionsComponentList','DamageEffectList','CommonDeaths','NormalHitEffects','CritialHitEffects','DeadHitEffects'}
object_arrays={'ServerEffectList','ClientEffectList','BulletComponents','TipsComponentList','EffectList','HitEffects'}
def load(path):
 j=json.loads(path.read_text('utf-8'));names=j['names']
 def fname(b,o):
  i,n=struct.unpack_from('<ii',b,o);return names[i]+('_'+str(n-1) if n else ''),o+8
 def reference(i):
  if not i:return None
  a=j['exports'][i-1] if i>0 else j['imports'][-i-1]
  return dict(ref=i,cls=a['cls'],name=a.get('path') or '.'.join(x for x in [a.get('outer'),a['name']] if x))
 def value(name,typ,b,extra=b''):
  if typ=='IntProperty':return struct.unpack('<i',b)[0]
  if typ=='FloatProperty':return struct.unpack('<f',b)[0]
  if typ=='BoolProperty':return bool(b[0])
  if typ=='ObjectProperty':return reference(struct.unpack('<i',b)[0])
  if typ=='ByteProperty':return fname(b,0)[0] if len(b)==8 else b.hex()
  if typ=='NameProperty':return fname(b,0)[0]
  if typ=='StructProperty':return tags(b,0)[0]
  if typ=='ArrayProperty':
   count=struct.unpack_from('<i',b)[0];at=4;rows=[]
   if name in struct_arrays:
    for _ in range(count):v,at=tags(b,at);rows.append(v)
   elif name in object_arrays:
    assert len(b)==4+count*4
    rows=[reference(i) for i in struct.unpack_from('<'+'i'*count,b,4)];at=len(b)
   elif name=='Anims':
    for _ in range(count):v,at=fname(b,at);rows.append(v)
   else:return {'count':count,'unparsed':True}
   assert at==len(b),(name,at,len(b));return rows
  return b.hex()
 def tags(b,at):
  out={}
  while True:
   name,at=fname(b,at)
   if name=='None':break
   typ,at=fname(b,at);size,arr=struct.unpack_from('<ii',b,at);at+=8;ex=b''
   if typ in ('ByteProperty','StructProperty'):ex=b[at:at+8];at+=8
   if typ=='BoolProperty':data=b[at:at+1];at+=1
   else:data=b[at:at+size];at+=size
   out[name]=value(name,typ,data,ex)
  return out,at
 records={r['index']+1:r for r in j['records']}
 def props(r,seen=()):
  assert r['index'] not in seen
  arch=r.get('archetypeId',0);out=props(records[arch],seen+(r['index'],)) if arch>0 and arch in records else {}
  for p in r['properties']:out[p['name']]=value(p['name'],p['type'],bytes.fromhex(p['data']),bytes.fromhex(p['extra']))
  return out
 result=[]
 for r in records.values():
  p=props(r)
  if r['cls']=='MMOAbility':
   result.append(dict(package=path.stem,name=r['name'],outer=r['outer'],spell=p.get('SpellCommonAttribute',{}).get('ID'),
    default_weapon=p.get('DefaultWeaponType','EWeaponType.EWT_Weapon_0'),hitgroups=p.get('ClientCommonAttribute',{}).get('HitGroupInfo',[]),
    spell_components=p.get('SpellComponentList',[]),cast_components=p.get('CastComponentList',[]),overrides=p.get('OverrideComponentList',[])))
  elif r['cls']=='AbilityHitPointComponent':
   result.append(dict(package=path.stem,name=r['name'],outer=r['outer'],ref=r['index']+1,hitpoint=p.get('HitPointId',0),server_effects=p.get('ServerEffectList',[]),client_effects=p.get('ClientEffectList',[])))
  elif r['cls'] in ('DamageProcessData','AbilityAnimationComponent','AbilityActionsComponent'):
   result.append(dict(package=path.stem,name=r['name'],outer=r['outer'],ref=r['index']+1,cls=r['cls'],properties=p))
 return result
all_rows=[]
for p in ROOT.glob('*.json'):
 if p.name!='component-audit.json':all_rows.extend(load(p))
(ROOT/'component-audit.json').write_text(json.dumps(all_rows,indent=2,ensure_ascii=False),'utf-8')
for r in all_rows:
 if r.get('spell') in [3200,32010,32034,32035,32170,1030,2531]:print(json.dumps(r,ensure_ascii=False))
print('Audited records',len(all_rows))
