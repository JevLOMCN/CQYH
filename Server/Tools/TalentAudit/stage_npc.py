"""Restore the actual WS talent NPC and reference spawn, preserving authored scene records."""
from pathlib import Path
import sys,json,struct,csv,io
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WorldServiceFix'))
import sync_basics as b,ws_settings_sync as c
from append_records import append_records,patch_field
from audit_world_services import scn
audit=Path(sys.argv[1]);out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True);root=Path('D:/1.05/server-runtime-ws/bin/commonconfig');raw=(root/'setting/npc.txt').read_bytes();h,p,rows,enc=b.load(raw);old_count=len(rows)
if not any(r.get('TemplateID')=='6493' for r in rows):
 src=json.loads((audit/'client-talent-npc.json').read_text(encoding='utf-8'));row={k:src.get(k,'0') or '0' for k in h};row['TemplateID']='6493';row['AIData']='6493';row['AIDataID']='0';rows.append(row)
npc=append_records(raw,h,rows[old_count:]);npc=patch_field(npc,h,'TemplateID',6493,'AIData',6493)
# Client NPC records do not define a native HP pattern. Pattern0 cannot spawn;
# use the existing stationary-NPC pattern and protect the permanent quest NPC.
for field,value in {'Pattern':100,'SpeciesType':2,'Invincible':1,'NeverBeHit':1,'ImmunePassiveMove':1,'CanbeThrown':0}.items():
 npc=patch_field(npc,h,'TemplateID',6493,field,value)
(out/'setting').mkdir(exist_ok=True);(out/'setting/npc.txt').write_bytes(npc)
# CScene::SpawnNpc requires a positive AI processor even for stationary NPCs.
# Copy a real inactive default row; never copy the Server/Client metadata row.
ai_file=root/'setting/new_ai.txt';ai_raw=ai_file.read_bytes();ai_text,ai_enc=c.decode_text(ai_raw);reader=csv.DictReader(io.StringIO(ai_text),delimiter='\t');ai_h=reader.fieldnames;ai_rows=list(reader);by_ai={r['AIID']:r for r in ai_rows if (r.get('AIID') or '').isdigit()}
assert by_ai['6155']['ScriptName']=='default'
if '6493' not in by_ai:
 ai=dict(by_ai['6155']);ai.update(AIID='6493',AIDescription='WS talent stationary NPC',Head='WS',ScriptName='default');ai_after=append_records(ai_raw,ai_h,[ai],key='AIID')
else:
 assert by_ai['6493']['ScriptName']=='default','Do not overwrite another AI';ai_after=ai_raw
assert (root/'script/newai/default/main.lua').is_file();(out/'setting/new_ai.txt').write_bytes(ai_after)
scene=next(r for r in b.load((root/'setting/scene.txt').read_bytes())[2] if r.get('SceneID')=='147');name=scene['ConfigName'];rel=Path('scene')/name/(name+'.scn');original=(root/rel).read_bytes();points=scn(root/rel)
reference=Path('D:/TLCY/天龙传永/游戏数据/Database/System/游戏地图/守卫刷新/147-6493-玛法游学者-(932,533).txt');guard=json.loads(reference.read_text(encoding='utf-8-sig'));gx,gy=map(int,guard['所处坐标'].split(','));x,y=(int((v-.5)*128*1024) for v in (gx,gy))
# Read the matching real PHX ground layer; do not guess the NPC's height.
phx=(root/'scene'/name/(name+'.phx')).read_bytes();tag,ver,mx,my,count=struct.unpack_from('<IIiiI',phx);assert ver==10;at=20+256*36;ground=None
for _ in range(count):
 zx,zy=struct.unpack_from('<HH',phx,at);n=struct.unpack_from('<i',phx,at+36)[0]
 if (zx,zy)==((gx-1)//4,(gy-1)//4):
  index=struct.unpack_from('<H',phx,at+4+2*(((gx-1)%4)*4+(gy-1)%4))[0];first,_,_,last=struct.unpack_from('<IIII',phx,at+97+16*index);assert not first&(1<<23) and not last&(1<<28),'Reference guard cell is not walkable';ground=(last&4095)*16*1024
 at+=97+16*(n+1)
assert ground is not None
blocks=[]
for i in range(struct.unpack_from('<i',original,8)[0]):
 kind,size,offset=struct.unpack_from('<iii',original,12+i*12);assert offset+size<=len(original);blocks.append((kind,size,offset,12+i*12))
added=False;scene_bytes=original
if not any(6493 in p['templates'] for p in points):
 _,size,offset,header=next(v for v in blocks if v[0]==1);count=struct.unpack_from('<i',original,offset)[0];assert size==4+count*148
 used={p['id'] for p in points if p['kind']=='single'};ident=max(used,default=0)+1;assert ident<1024
 record=bytearray(148);struct.pack_into('<ii',record,0,6493,ident);struct.pack_into('<iii',record,16,x,y,ground);struct.pack_into('<HH',record,28,0,guard['所处方向']);struct.pack_into('<iiii',record,60,1,1,10000,10000)
 insertion=offset+size;changed=bytearray(original[:insertion]+record+original[insertion:]);struct.pack_into('<i',changed,offset,count+1);struct.pack_into('<i',changed,header+4,size+148)
 for _,block_size,block_offset,block_header in blocks:
  if block_offset>=insertion:struct.pack_into('<i',changed,block_header+8,block_offset+148)
  if block_header!=header:
   new_offset=block_offset+(148 if block_offset>=insertion else 0);assert changed[new_offset:new_offset+block_size]==original[block_offset:block_offset+block_size]
 assert changed[offset+4:offset+size]==original[offset+4:offset+size]
 scene_bytes=bytes(changed);added=True
target=out/rel;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(scene_bytes);assert len(scn(target))==len(points)+int(added)
report={'npc':6493,'map':147,'reference':str(reference),'reference_grid':[gx,gy],'native_cm':[x/1024,y/1024,ground/1024],'height':'actual PHX ground cell','npc_before':c.sha(raw),'npc_after':c.sha(npc),'scene_relative':str(rel),'scene_before':c.sha(original),'scene_after':c.sha(target.read_bytes()),'spawn_added':added,'old_records_preserved':True,'deployed':False}
report.update(ai_before=c.sha(ai_raw),ai_after=c.sha(ai_after),native_ai=6493,ai_reference=6155)
(out/'npc-manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps(report))
