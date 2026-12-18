from pathlib import Path
import sys,csv,io,struct,json,hashlib,os
R=Path('D:/1.05/1.05CQYH/CQYH');C=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).parent;O=C/'candidate';S=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting')
sys.path.insert(0,str(R/'Server/Tools/WsSettingsSync'));import ws_settings_sync as w
S=Path(os.environ.get('CQYH_MOUNT_INPUTS',str(S)))
keys=w.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
CL=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config')
def table(raw):
 t,e=w.decode_text(raw);rd=csv.DictReader(io.StringIO(t),delimiter='\t');return rd.fieldnames,list(rd),e
def client(n):return table(w.source_text((CL/n).read_bytes(),keys)[0].encode('utf-8'))[:2]
def append_file(base,headers,rows,enc):
 st=io.StringIO();wr=csv.writer(st,delimiter='\t',lineterminator='\r\n');wr.writerows([[r[h] for h in headers] for r in rows]);suffix=st.getvalue().encode(enc)
 if enc=='utf-16':suffix=suffix[2:]
 if enc=='utf-8-sig':suffix=suffix[3:]
 return base+suffix
blob=bytearray((O/'modifier_tree.mdf').read_bytes());stride=3236;_,_,count=struct.unpack_from('<IIi',blob);nodes=[]
def node(kind,func,params=(0,0,0),nextid=0):
 idx=count+len(nodes);b=bytearray(stride);struct.pack_into('<6i',b,0,kind,0,0,0,nextid,func);name=f'WS_Mount_{idx}'.encode();b[24:24+len(name)]=name
 for k,v in enumerate(params):
  at=152+k*1028
  if isinstance(v,str) and v.startswith('X'):struct.pack_into('<i',b,at,int(v[1:]))
  else:
   s=str(v).encode();b[at+4:at+4+len(s)]=s
 nodes.append(b);return idx
single=node(0,5);tick=node(0,63);invisible=node(0,224);freeze=node(0,84);missile=node(2,2)
active={id:node(0,268,(id,0,0)) for id in [45878,45986]}
recovery=node(0,268,(45873,0,0))
def attrs(items):
 root=0;previous=None
 for attr,value in items:
  idx=node(0,1,(attr,value,0))
  if previous is not None:struct.pack_into('<i',nodes[previous-count],16,idx)
  else:root=idx
  previous=idx
 return root
definitions={
 45879:{'attrs':[(18,'X1'),(19,'X2')]},45883:{},45889:{'node':invisible},
 45906:{},45908:{'attrs':[(3,5)]},45909:{'attrs':[(5,5)]},45911:{'attrs':[(3,5)]},45912:{'attrs':[(5,5)]},
 45919:{'attrs':[(18,-63),(19,-63)]},45921:{'hot':True,'interval':2000,'delay':1000},
 45926:{'hot':True,'interval':5000,'delay':5000},45927:{'hot':True,'interval':2000,'delay':2000},
 45929:{'attrs':[(16,'X1')]},45932:{'attrs':[(16,'X1')]},45933:{},45935:{},45937:{},
 45966:{},45973:{},45974:{'dot':True,'interval':2000,'delay':2000,'resist':1},
 45977:{},45978:{'save':True},45981:{},45982:{},45984:{'attrs':[(18,125),(19,250)],'negative':True},
 45985:{'attrs':[(16,500)]},45986:{},45987:{'attrs':[(16,500)]},
 45994:{'node':freeze,'negative':True},45995:{'dot':True,'interval':2000,'delay':2000,'resist':4},
 45996:{'attrs':[(18,250),(19,250),(2,-3),(3,-3),(4,-3),(5,-3)],'negative':True}}
araw=(O/'aura.txt').read_bytes();h,existing,enc=table(araw);auraClient={r['TemplateID']:r for r in client('aura.txt')[1] if r['TemplateID'].isdigit()}
ids={r['TemplateID'] for r in existing};added=[]
for id,d in definitions.items():
 assert str(id) not in ids,str(id)
 row={k:'0' for k in h};row.update(Index=auraClient.get(str(id),{}).get('Index',f'SpecialItem.{id}_DriveSpell'),PackageFolder='',TemplateID=str(id),BuffName=auraClient.get(str(id),{}).get('BuffName',f'Mount {id}'),Category='2' if d.get('negative') or d.get('dot') else '1',Type='0',Group=str(id),Duration='1987200000',RemoveWhenDead='0' if d.get('save') else '1',SaveToDB='1' if d.get('save') else '0',OfflineTimeValid='1' if d.get('save') else '0',InitStackCount='1',MaxStackCount='1',DisplayGroup='1',StackSameIdSameCaster='1',StackSameTypeSameCaster='3',StackSameGroupSameCaster='3',StackSameIdDiffCaster='1',StackSameTypeDiffCaster='3',StackSameGroupDiffCaster='3')
 row['OnAppendID']=str(attrs(d['attrs']) if 'attrs' in d else d.get('node',0))
 if d.get('hot') or d.get('dot'):
  row.update(OnTimeupID=str(tick),Interval=str(d['interval']),Delay=str(d['delay']),EffectValueX='1',AttackType='2',IgnoreDefense='1',ResistType=str(d.get('resist',0)))
 added.append(row)
# Native recovery attributes are divisors, unlike the reference's five-point
# periodic regeneration. Keep normal regeneration untouched and heal every6s.
for row in existing:
 if row['TemplateID']=='45873':row.update(OnAppendID='0',OnTimeupID=str(recovery),Delay='6000',Interval='6000')
stream=io.StringIO();wr=csv.writer(stream,delimiter='\t',lineterminator='\r\n');wr.writerow(h);wr.writerows([[r[k] for k in h] for r in existing+added]);(O/'aura.txt').write_bytes(stream.getvalue().encode(enc))
# Preserve original spell rows, touching only the two authored active entrances.
raw=(S/'spell.txt').read_bytes();h,rows,enc=table(raw)
for r in rows:
 id=r.get('SpellCommonAttribute.ID','')
 if id.isdigit() and int(id) in active:
  r['SpellCommonAttribute.OnCast']=str(active[int(id)]);r['SpellCommonAttribute.OnExCast1']='0'
  r['SpellCommonAttribute.CanCastOnMount']='1'
  # Both are controlled by the actual riding mount in the native hook.
  r['SpellCommonAttribute.LockType']='3' if id=='45878' else '0'
stream=io.StringIO();wr=csv.writer(stream,delimiter='\t',lineterminator='\r\n');wr.writerow(h);wr.writerows([[r[k] for k in h] for r in rows]);(O/'spell.txt').write_bytes(stream.getvalue().encode(enc))
# Real static fields, with client archetype references copied from existing assets.
raw=(S/'missile.txt').read_bytes();h,rows,enc=table(raw);client_h,client_rows=client('missile.txt')
byid={r['ID']:r for r in rows};cbyid={r['ID']:r for r in client_rows};assert '25340' in cbyid
fire=dict(cbyid['25340']);fire.update(ID='45882',LifeTime='2000',RangeType='7',RangeParam1='1',Delay='1000',Interval='1000',MaxCollisionCount='32',MaxTargetCountPerCollision='16',OnTimeupID=str(missile),OnCollisionID='0',OnCreateID='0',OnInitID='0',OnRemoveID='0',OnCharEnterID='0',OnCharLeaveID='0')
assert '45882' not in byid
rows.append(fire)
for r in rows:
 if r['ID']=='45952':r.update(LifeTime='10000',Interval='1000',Delay='1000',MaxCollisionCount='320',MaxTargetCountPerCollision='32',OnTimeupID=str(missile),OnCollisionID='0')
stream=io.StringIO();wr=csv.writer(stream,delimiter='\t',lineterminator='\r\n');wr.writerow(h);wr.writerows([[r[k] for k in h] for r in rows]);(O/'missile.txt').write_bytes(stream.getvalue().encode(enc))
# Client only adds two IDs, preserving all old rows and metadata; no executable changes.
client_raw=(CL/'missile.txt').read_bytes();text,client_enc,mode=w.source_text(client_raw,keys);header,cr,_=table(text.encode('utf-8'));existing_ids={r['ID'] for r in cr}
new=[]
for id,src in [('45882',fire),('45952',byid['45952'])]:
 if id not in existing_ids:
  row=dict(src);row['Index']=cbyid['25340']['Index'] if id=='45882' else byid['45952']['Index'];new.append(row)
plain=text.encode(client_enc);plain=append_file(plain,header,new,client_enc)
inverse=[bytes(row.index(i) for i in range(256)) for row in keys];candidate=w.decrypt(plain,inverse) if mode=='ws-positional' else plain
assert w.source_text(candidate,keys)[0]==w.decode_text(plain)[0]
(O/'client').mkdir(exist_ok=True);(O/'client/missile.txt').write_bytes(candidate)
# The shipped active rows must also allow mounted casting client-side.
for filename in ['spell.txt','spell_fast.txt']:
 if not (CL/filename).exists():continue
 raw=(CL/filename).read_bytes();txt,encoding,kind=w.source_text(raw,keys);hh,rr,_=table(txt.encode('utf-8'));changed=0
 for row in rr:
  id=row.get('SpellCommonAttribute.ID','')
  if id in ['45878','45986']:
   row['SpellCommonAttribute.CanCastOnMount']='1';row['SpellCommonAttribute.LockType']='3' if id=='45878' else '0';changed+=1
 assert changed==2,(filename,changed)
 st=io.StringIO();ww=csv.writer(st,delimiter='\t',lineterminator='\r\n');ww.writerow(hh);ww.writerows([[r[key] for key in hh] for r in rr]);plain=st.getvalue().encode(encoding)
 data=w.decrypt(plain,inverse) if kind=='ws-positional' else plain;assert w.source_text(data,keys)[0]==w.decode_text(plain)[0]
 (O/'client'/filename).write_bytes(data)
struct.pack_into('<i',blob,8,count+len(nodes));blob.extend(b''.join(nodes));(O/'modifier_tree.mdf').write_bytes(blob)
(R/'Server/NewServer/inc/gameworld/mount_effect_nodes.h').write_text('#pragma once\nnamespace cqyh { namespace mount {\nconstexpr int MountNodeSingleDamage='+str(single)+';\nconstexpr int MountDamageSignature=5066324;\n} }\n',encoding='utf-8')
bleed=sorted(int(id) for id,row in auraClient.items() if '流血' in row.get('BuffName','') or 'bleed' in row.get('BuffName','').lower())
(O/'ws_mount_bleed.txt').write_text('# Native WS aura IDs explicitly described as bleeding\n'+'\n'.join(map(str,bleed))+'\n',encoding='ascii')
files=['aura.txt','spell.txt','missile.txt','modifier_tree.mdf'];sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
(C/'extended-candidate.json').write_text(json.dumps({'new_aura_ids':list(definitions),'new_nodes':len(nodes),'files':{n:{'input':sha(S/n),'candidate':sha(O/n)} for n in files},'client':{'input':sha(CL/'missile.txt'),'candidate':sha(O/'client/missile.txt'),'new_ids':[r['ID'] for r in new]},'reconstructed':{'cloud_max_hp':100,'rabbit_heal_tick':5,'scorpion_poison_tick':5,'ice_retaliate_damage':20,'ice_retaliate_cooldown_ms':20000,'dragon_freeze_chance':20,'phoenix_burn_chance':20,'holy_defense':10,'pegasus_holy':10,'baize_boost_damage':8}},ensure_ascii=False,indent=2),encoding='utf-8')
print('EXTENDED_MOUNT_DATA',len(definitions),len(nodes),'client',len(new))
