from pathlib import Path
import hashlib,json,csv,io,ast,shutil,zipfile,sys
R=Path('D:/1.05/1.05CQYH/CQYH');RT=Path('D:/1.05/releases/ws-release-20261201-v2/runtime');CL=Path('D:/WSCY/CQYH_无双/CQYH_无双');A=Path('D:/1.05/compat-audit-20261206');name='Mount-AutoBattle-Riding-20261206';out=Path('D:/1.05/releases')/name;archive=out.with_suffix('.zip')
assert not out.exists() and not archive.exists(),'Existing release is preserved; use a new explicit version'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
cast=json.loads((A/'mount-cast/HANDOFF.json').read_text(encoding='utf-8'));battle=json.loads((A/'mount-battle/LOCAL_HANDOFF.json').read_text(encoding='utf-8'));assert cast['local_ready']
assert sha(RT/'bin/gameserver/gameserver64.exe')==cast['gs']=='74d82234b9314e7fa5d5507bbeb14f9acf7ef5e288b4ce8a2ad9971c43095b62'
assert sha(CL/'Binaries/Win64/ws_105_visual_patch.dll')==cast['dll']=='bae39cd64d77118c1a539bf8c72c87df52d53b4877c937de9944f41e31707451'
for n,digest in battle['setting_files'].items():assert sha(RT/'bin/commonconfig/setting'/n)==digest,n
client_expected=json.loads((R/'Client/Patches/WS-20261206/manifest.json').read_text(encoding='utf-8'))
for item in client_expected['files']:assert sha(CL/item['path'])==item['sha256'],item['path']
sys.path.insert(0,str(R/'Server/Tools/WsSettingsSync'));import ws_settings_sync as w
settings=['aura.txt','modifier_tree.mdf','spell.txt','missile.txt','ws_mount_defaults.txt','ws_mount_effects.txt','ws_mount_bleed.txt','ws_auto_battle_targets.txt','ws_auto_loot.txt']
for n in ['aura.txt','spell.txt','missile.txt']:
 text,enc=w.decode_text((RT/'bin/commonconfig/setting'/n).read_bytes());rows=list(csv.reader(io.StringIO(text),delimiter='\t'));assert all(len(row)==len(rows[0]) for row in rows if any(row)),n
ast.parse((RT/'ws_runtime.py').read_text(encoding='utf-8-sig'))
entries=[]
def add(src,relative,kind):
 assert src.is_file(),src
 entries.append((src,relative,kind,sha(src)))
add(RT/'bin/gameserver/gameserver64.exe','服务端/runtime/bin/gameserver/gameserver64.exe','server-required')
for n in settings:add(RT/'bin/commonconfig/setting'/n,'服务端/runtime/bin/commonconfig/setting/'+n,'server-required')
for n in ['Binaries/Win64/ws_105_visual_patch.dll','MMOGame/Config/spell.txt','MMOGame/Config/missile.txt']:add(CL/n,'客户端/'+n,'client-required')
add(RT/'ws_runtime.py','附加可选/账号服旧PID修复/runtime/ws_runtime.py','optional-runtime-code')
add(R/'Documentation/WS_RELEASE_MOUNT_AUTO_RIDING_20261206.md','发布说明.md','notes')
for n in ['LOCAL_ACCEPTANCE_20261206.md','MOUNT_CAST_20261206.md']:add(R/'Server/Tools/MountSkillAudit'/n,'参考文档/'+n,'notes')
assert len({row[1] for row in entries})==len(entries)
for _,relative,_,_ in entries:
 p=Path(relative);assert p.name.casefold() not in ['item.txt','shop.txt','launcher.json','console.json','accounts.json','processes.json','control.py']
 assert p.suffix.casefold() not in ['.ini','.sql','.pdb','.log','.dmp']
out.mkdir();records=[]
for src,relative,kind,before in entries:
 dst=out/relative;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)
 assert sha(src)==before==sha(dst),relative
 records.append({'path':relative,'kind':kind,'size':dst.stat().st_size,'sha256':before})
metadata={'release':name,'branch':'codex/ws-sync-105','base_commit':'8518cfc5','distribution':'direct file overlay, existing WS v2 installation','server_required_files':10,'client_required_files':3,'optional_files':1,'no_install_script':True,'runtime_or_remote_lifecycle_changed_for_packaging':False,'remote_deployed':False,'gui_verified':False,'server_gs':cast['gs'],'client_dll':cast['dll'],'unchanged_dependencies':{n:sha(RT/'bin'/n) for n in ['gateserver/gateserver64.exe','manageserver/manageserver64.exe','commonconfig/setting/mount.txt','commonconfig/setting/mount_power.txt']},'files':records}
(out/'文件校验.json').write_text(json.dumps(metadata,ensure_ascii=False,indent=2),encoding='utf-8')
all_files=sorted(p for p in out.rglob('*') if p.is_file());assert len(all_files)==18
with zipfile.ZipFile(archive,'x',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for p in all_files:z.write(p,p.relative_to(out).as_posix())
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None;assert set(z.namelist())=={p.relative_to(out).as_posix() for p in all_files}
 for p in all_files:
  assert hashlib.sha256(z.read(p.relative_to(out).as_posix())).hexdigest()==sha(p)
digest=sha(archive);checksum=Path(str(archive)+'.sha256.txt');checksum.write_text(digest+'  '+archive.name+'\n',encoding='ascii')
report={'release_dir':str(out),'zip':str(archive),'zip_sha256':digest,'zip_size':archive.stat().st_size,'file_count':len(all_files),'deployment_files':14,'crc_verified':True,'archive_each_file_sha_verified':True,'remote_touched':False,'local_restart_for_packaging':False}
audit=A/'mount-release';audit.mkdir(exist_ok=True);(audit/'ACCEPTANCE.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(report,ensure_ascii=False,indent=2))
