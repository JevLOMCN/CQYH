from pathlib import Path
import json,struct,re,copy
S=Path(__file__).resolve().parent
audit=json.loads((S/'assets/component-audit.json').read_text('utf-8'))
plans=[];changes=[]
for source in sorted((S/'assets').glob('32*.json')):
 j=json.loads(source.read_text('utf-8'));names=j['names'].copy();stock_names=len(names);edits=[]
 def name(n):
  # UE3 serializes a trailing _number as the FName number, not as an
  # unrelated name-table string. Retain that canonical representation.
  m=re.fullmatch(r'(.+)_([0-9]+)',n)
  base,number=(m[1],int(m[2])+1) if m else (n,0)
  if base not in names:names.append(base)
  return struct.pack('<ii',names.index(base),number)
 def rdname(b,o):
  i,c=struct.unpack_from('<ii',b,o)
  return names[i]+('_'+str(c-1) if c else '')
 def tags(b,at=0):
  out=[]
  while True:
   start=at;n=rdname(b,at);at+=8
   if n=='None':return out,at
   typ=rdname(b,at);size,idx=struct.unpack_from('<ii',b,at+8);at+=16
   if typ in ('ByteProperty','StructProperty'):at+=8
   val=at;at+=1 if typ=='BoolProperty' else size
   out.append(dict(name=n,type=typ,start=start,value=val,end=at))
 def tag(n,typ,value,extra=b''):
  return name(n)+name(typ)+struct.pack('<ii',len(value),0)+extra+value
 def enumtag(n,enum,v):return tag(n,'ByteProperty',name(v),name(enum))
 def fields(row):
  ts,end=tags(row);assert end==len(row)
  return {t['name']:t for t in ts}
 def getenum(row,field):
  f=fields(row).get(field);return rdname(row,f['value']) if f else None
 def setenum(row,field,v):
  f=fields(row)[field];assert f['type']=='ByteProperty' and f['end']-f['value']==8
  return row[:f['value']]+name(v)+row[f['end']:]
 def mkrow(weapon,hit):
  return enumtag('WeaponType','EWeaponType',weapon)+enumtag('WeaponHitType','EWeaponHitType',hit)+enumtag('DirectionType','EHitDirectionType','EHDT_Type0')+tag('NoUse','ByteProperty',b'\0',name('None'))+name('None')
 text=source.with_suffix('.txt').read_text('utf-8')
 for r in j['records']:
  if r['cls']!='MMOAbility':continue
  block=next(x for x in text.split('OBJECT ') if x.startswith(r['name']+' CLASS MMOAbility '))
  common=block.splitlines()[1]
  attack=re.search(r'AttackType=([^,]+)',common)
  if not attack:continue
  spell=int(re.search(r'ID=(\d+)',common).group(1))
  root=next(p for p in r['properties'] if p['name']=='ClientCommonAttribute')
  original=bytes.fromhex(root['data']);ts,end=tags(original);assert end==len(original)
  hg=next((t for t in ts if t['name']=='HitGroupInfo'),None)
  rows=[]
  if hg:
   data=original[hg['value']:hg['end']];count=struct.unpack_from('<i',data)[0];at=4
   for _ in range(count):start=at;_,at=tags(data,at);rows.append(data[start:at])
   assert at==len(data)
  before=[dict(weapon=getenum(row,'WeaponType'),hit=getenum(row,'WeaponHitType')) for row in rows]
  by_weapon={getenum(row,'WeaponType'):i for i,row in enumerate(rows)}
  assert len(by_weapon)==len(rows)
  inherited=next((a for a in audit if a.get('spell')==spell and a['package']==source.stem and a['name']==r['name']),None)
  # Preserve each template's existing meaningful hit group as the authority.
  base=next((row for w in ['EWT_Weapon_0','EWT_Weapon_1'] for row in rows if getenum(row,'WeaponType')==w and getenum(row,'WeaponHitType') not in (None,'EWHT_HitType0')),None)
  hit=getenum(base,'WeaponHitType') if base else 'EWHT_HitType5' if attack.group(1).endswith('E_spat_Phy') else 'EWHT_HitType6'
  for weapon in ['EWT_Weapon_0','EWT_Weapon_13']:
   index=by_weapon.get(weapon)
   if index is not None:
    if getenum(rows[index],'WeaponHitType') in (None,'EWHT_HitType0'):
     rows[index]=setenum(rows[index],'WeaponHitType',hit)
   else:
    rows.append(setenum(base,'WeaponType',weapon) if base else mkrow(weapon,hit))
  after=[dict(weapon=getenum(row,'WeaponType'),hit=getenum(row,'WeaponHitType')) for row in rows]
  if before==after:continue
  payload=struct.pack('<i',len(rows))+b''.join(rows)
  if hg:
   new=original[:hg['start']]+tag('HitGroupInfo','ArrayProperty',payload)+original[hg['end']:]
  else:new=original[:-8]+tag('HitGroupInfo','ArrayProperty',payload)+original[-8:]
  # Only the single nested HitGroupInfo field changes; every other field/tag
  # is retained as the stock byte slice, including all skill animations.
  nts,nend=tags(new);assert nend==len(new)
  assert [new[t['start']:t['end']] for t in nts if t['name']!='HitGroupInfo']==[original[t['start']:t['end']] for t in ts if t['name']!='HitGroupInfo']
  edits.append(dict(export_index=r['index'],object=r['name'],spell=spell,property='ClientCommonAttribute',stock=original.hex(),candidate=new.hex()))
  changes.append(dict(package=source.stem,object=r['name'],spell=spell,attack_type=attack.group(1),before=before,after=after))
 if edits:plans.append(dict(package=source.stem,source_plain=str(source.with_suffix('.upk')),member='MMOContent\\06_Ability\\01_Players\\07_Sorcerer\\'+source.stem+'.upk',new_names=names[stock_names:],edits=edits))
(S/'hitgroup-patchplan.json').write_text(json.dumps(dict(archive='MMOGame/CookedPC/00041.pak',packages=plans,changes=changes),indent=2,ensure_ascii=False),'utf-8')
print('Packages',len(plans),'attack templates',len(changes),'new groups',sum(len(c['after'])-len(c['before']) for c in changes))
print('Template IDs',sorted(set(c['spell'] for c in changes)))
