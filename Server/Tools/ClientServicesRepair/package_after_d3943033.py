"""Package direct-overlay files since d3943033; no lifecycle or test execution."""
from pathlib import Path
import hashlib,json,shutil,subprocess,zipfile
R=Path(__file__).resolve().parents[3]
A=Path('D:/1.05/compat-audit-20261207/final-after-d3943033')
P=Path('D:/1.05/compat-audit-20261207/potions-privilege')
W=Path('D:/1.05/compat-audit-20261207/warrior-swing-trace')
RT=Path('D:/1.05/releases/ws-release-20261201-v2/runtime')
CL=Path('D:/WSCY/CQYH_无双/CQYH_无双')
NAME='Final-After-d3943033-20261207'
OUT=Path('D:/1.05/releases')/NAME
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 archive=OUT.with_suffix('.zip')
 assert not OUT.exists() and not archive.exists(),'Preserve previous output'
 base=subprocess.check_output(['git','rev-parse','d3943033'],cwd=R,text=True).strip()
 branch=subprocess.check_output(['git','branch','--show-current'],cwd=R,text=True).strip()
 assert branch=='codex/ws-sync-105'
 expected={Path(v['target']):v['after'] for v in json.loads((P/'deployment.json').read_text('utf8'))['files']}
 for v in json.loads((W/'deployment.json').read_text('utf8'))['files']:
  target=Path(v['target'])
  if target.is_relative_to(CL) and target.suffix.lower() in ('.dll','.upk'):expected[target]=v['after']
 server=['bin/gameserver/gameserver64.exe','bin/gateserver/gateserver64.exe','bin/commonconfig/setting/item.txt','bin/commonconfig/script/newai/6167_MoChongKu/main.lua','bin/commonconfig/script/newai/6167_MoChongKu/main.uh','bin/commonconfig/script/stringtable/stringtable.lh']
 client=['Binaries/Win64/ws_105_visual_patch.dll','MMOGame/Config/item.txt','MMOGame/Config/item_fast.txt']
 root='MMOGame/CookedPC/MMOContent/06_Ability/01_Players/01_Warrior/'
 client +=[root+n+'.upk' for n in ['1030_cq_normal','1033_cq_PunctureSword','1036_cq_FireSword','1038_cq_FlameSword','1043_cq_JuniorFireSword','1051_cq_PrimaryMoonSword']]
 entries=[]
 for rel in server:
  src=A/'gameserver64.exe' if rel==server[0] else RT/rel
  if rel!=server[0]:assert sha(src)==expected[src],src
  entries.append((src,'服务端/runtime/'+rel,'server-required'))
 for rel in client:
  src=CL/rel;assert sha(src)==expected[src],src
  entries.append((src,'客户端/'+rel,'client-required'))
 entries.append((R/'Documentation/WS_RELEASE_AFTER_D3943033_20261207.md','发布说明.md','notes'))
 for name in ['WARRIOR_SWING_TRACE_20261207.md','POTIONS_PRIVILEGE_20261207.md']:
  entries.append((R/'Server/Tools/ClientServicesRepair'/name,'修复记录/'+name,'reference'))
 OUT.mkdir();files=[]
 for src,rel,kind in entries:
  dst=OUT/rel;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)
  files.append({'path':rel,'kind':kind,'size':dst.stat().st_size,'sha256':sha(dst)})
 changes=subprocess.check_output(['git','diff','--name-status',base],cwd=R,text=True,encoding='utf8')
 record='基线提交：'+base+'\n分支：'+branch+'\n\n本次源码和文档变更（尚未提交）：\n'+changes+'\n客户端必需文件：\n'+'\n'.join(client)+'\n\n被忽略的客户端源码、生成资源和新增文件以本包清单及专题记录为准。\n'
 (OUT/'修改记录.txt').write_text(record,encoding='utf8')
 meta={'release':NAME,'branch':branch,'base_commit':base,'server_files':len(server),'client_files':len(client),'single_source_incremental_build':'Server/NewServer/src/gameworld/message/message_handler.cpp','cooldown_notice':'silent; cooldown unchanged','tests_run_this_turn':False,'lifecycle_run_this_turn':False,'remote_touched':False,'local_runtime_replaced_this_turn':False,'gui_verified_for_this_final_gs':False,'warrior_user_reported_no_repro':True,'files':files}
 (OUT/'文件校验.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2),encoding='utf8')
 payload=sorted(p for p in OUT.rglob('*') if p.is_file())
 with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
  for p in payload:z.write(p,p.relative_to(OUT).as_posix())
 digest=sha(archive);archive.with_suffix('.zip.sha256.txt').write_text(digest+'  '+archive.name+'\n',encoding='ascii')
 delivery={'release_directory':str(OUT),'zip':str(archive),'zip_size':archive.stat().st_size,'zip_sha256':digest,'file_count':len(payload),'server_files':6,'client_files':9,'gs_sha256':sha(A/'gameserver64.exe'),'tests_run':False,'local_or_remote_lifecycle_run':False}
 (A/'delivery.json').write_text(json.dumps(delivery,ensure_ascii=False,indent=2),encoding='utf8')
 shutil.copy2(OUT/'文件校验.json',A/'files.json')
 print(json.dumps(delivery,ensure_ascii=False,indent=2))
if __name__=='__main__':main()
