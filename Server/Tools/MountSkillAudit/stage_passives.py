from pathlib import Path
import csv,io,json,struct,hashlib,sys,os
R=Path('D:/1.05/1.05CQYH/CQYH');S=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting');C=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).parent;REF=Path('D:/soft/AAAyongheng/start-learling-english/CYServer/Database/System/技能数据/Buff数据')
sys.path.insert(0,str(R/'Server/Tools/WsSettingsSync'));import ws_settings_sync as w
S=Path(os.environ.get('CQYH_MOUNT_INPUTS',str(S)))
out=C/'candidate';out.mkdir(exist_ok=True)
ids=[45873,45924,45989,45972,45968,45991,45997];attrs={};definitions={}
for id in ids[:4]:
 files=list(REF.glob(str(id)+'-*.txt'));assert len(files)==1
 d=json.loads(w.decode_text(files[0].read_bytes())[0]);assert d['Buff编号']==id
 a=[(int(v['属性']),int(v['零级'])) for v in d['属性增减']];assert all(1<=key<65 for key,value in a)
 attrs[id]=a;definitions[id]={'file':str(files[0]),'sha256':hashlib.sha256(files[0].read_bytes()).hexdigest(),'attributes':a}
# Marker auras retain runtime X parameters. Wave stat values come from the
# separate editable configuration, not immutable MDF literals.
for id in [45968,45991]:attrs[id]=[];definitions[id]={'reconstructed':True,'attributes':[]}
attrs[45997]=[(22,0),(21,0)];definitions[45997]={'reconstructed':True,'attributes':[(22,0),(21,0)],'parameters':['wave_magic_dodge','wave_agility']}
raw=(S/'modifier_tree.mdf').read_bytes();tag,version,count=struct.unpack_from('<IIi',raw);stride=3236;assert tag==0x46434b4d and version==4 and len(raw)==12+count*stride
nodes=[];roots={}
for id in ids:
 roots[id]=count+len(nodes) if attrs[id] else 0
 for i,(attribute,value) in enumerate(attrs[id]):
  node=bytearray(stride);idx=count+len(nodes);nextid=idx+1 if i+1<len(attrs[id]) else 0
  struct.pack_into('<6i',node,0,0,0,0,0,nextid,1)
  name=('WS105_Mount_Attr_'+str(id)+'_'+str(attribute)).encode('ascii');node[24:24+len(name)]=name
  for n,x in enumerate([attribute,value,0]):
   at=152+n*1028;struct.pack_into('<i',node,at,0)
   expr=str(x).encode('ascii');node[at+4:at+4+len(expr)]=expr
  if id==45997:struct.pack_into('<i',node,152+1028,i+1) # X1/X2, parameter type
  nodes.append(node)
patched=bytearray(raw);struct.pack_into('<i',patched,8,count+len(nodes));patched.extend(b''.join(nodes))
assert patched[12:12+count*stride]==raw[12:]
(out/'modifier_tree.mdf').write_bytes(patched)
araw=(S/'aura.txt').read_bytes();text,enc=w.decode_text(araw);reader=csv.DictReader(io.StringIO(text),delimiter='\t');existing=list(reader);headers=reader.fieldnames
assert not any(r['TemplateID'] in set(map(str,ids)) for r in existing)
k=w.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None);cl=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt')
client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(w.source_text(cl.read_bytes(),k)[0]),delimiter='\t') if r.get('TemplateID','').isdigit()}
stream=io.StringIO(newline='');writer=csv.writer(stream,delimiter='\t',lineterminator='\r\n')
for id in ids:
 row={name:'0' for name in headers};row.update({'Index':client.get(str(id),{}).get('Index','SpecialItem.WS105_'+str(id)),'PackageFolder':'','TemplateID':str(id),'BuffName':client.get(str(id),{}).get('BuffName',str(id)),'Duration':'1987200000','RemoveWhenDead':'1','Category':'1','InitStackCount':'1','MaxStackCount':'1','OnAppendID':str(roots[id]),'StackSameIdSameCaster':'3','StackSameTypeSameCaster':'3','StackSameGroupSameCaster':'3','StackSameIdDiffCaster':'3','StackSameTypeDiffCaster':'3','StackSameGroupDiffCaster':'3','DisplayGroup':'1'})
 row['Group']=str(id)
 writer.writerow([row[n] for n in headers])
suffix=stream.getvalue().encode(enc)
if enc.lower() in ['utf-16','utf-8-sig']:suffix=suffix[2:] if enc.lower()=='utf-16' else suffix[3:]
assert text.endswith(('\n','\r'));(out/'aura.txt').write_bytes(araw+suffix)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
(C/'passive-candidate.json').write_text(json.dumps({'definitions':definitions,'roots':roots,'appended_nodes':len(nodes),'original_nodes_preserved':True,'files':{n:{'input':sha(S/n),'candidate':sha(out/n)} for n in ['aura.txt','modifier_tree.mdf']},'gui_verified':False},ensure_ascii=False,indent=2),encoding='utf-8')
print('MOUNT_PASSIVE_CANDIDATE',len(ids),len(nodes),roots)
