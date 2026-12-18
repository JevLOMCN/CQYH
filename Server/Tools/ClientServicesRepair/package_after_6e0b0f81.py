"""Create the reviewed direct-overlay release; never operates game lifecycles."""
from pathlib import Path
import hashlib,json,shutil,subprocess,zipfile
ROOT=Path(__file__).resolve().parents[3]
RT=Path('D:/1.05/releases/ws-release-20261201-v2/runtime')
CLIENT=Path('D:/WSCY/CQYH_无双/CQYH_无双')
NAME='Final-After-6e0b0f81-20261207'
OUT=Path('D:/1.05/releases')/NAME
AUDIT=Path('D:/1.05/compat-audit-20261207/final-after-6e0b0f81')
EXPECTED=[
 (RT,'bin/gameserver/gameserver64.exe','服务端/runtime/','2f69d574fc0a63408452f090e4c8e7df21a696ed76a466613b97c5c5d1ff7c69'),
 (RT,'bin/commonconfig/script/newai/6167_MoChongKu/main.lua','服务端/runtime/','ad023b50a791c4246bf46b66b897c67dd186146a7bd2543bed65d99fb09cc1e6'),
 (RT,'bin/commonconfig/script/newai/6167_MoChongKu/main.uh','服务端/runtime/','290353ebfb015db212445d286f84d3d325dde514d02e7739b81dae2c5d265223'),
 (CLIENT,'Binaries/Win64/ws_105_visual_patch.dll','客户端/','a8e97dd291c74fc570d54e3c4c8f99ccd48618d7b2154c779632eeac6d299fea'),
 (CLIENT,'MMOGame/Config/mount_power.txt','客户端/','be0f85b4bac3ed6636be39f66fccf618a23fda2104dfb89b80e909c82e9cb4b5')]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def git(*args):return subprocess.check_output(['git',*args],cwd=ROOT,text=True,encoding='utf-8').strip()
def main():
 archive=OUT.with_suffix('.zip')
 assert not OUT.exists() and not archive.exists(),'Do not overwrite an existing delivery'
 head=git('rev-parse','HEAD');branch=git('branch','--show-current')
 assert head.startswith('6e0b0f81') and branch=='codex/ws-sync-105'
 for root,rel,_,digest in EXPECTED:assert sha(root/rel)==digest,rel+' changed since review'
 assert sha(CLIENT/'Binaries/Win64/MMOGame-Win64-Shipping.exe')=='148c90fd0ab21c001f043a1fad9ecc493ad28f6c44fc1eae76374f86cb7744bb'
 for root,rel,_,_ in EXPECTED[1:3]:assert (root/rel).read_bytes()==(ROOT/'Server/NewServer'/rel).read_bytes()
 OUT.mkdir();AUDIT.mkdir(exist_ok=True);files=[]
 def add(src,rel,kind):
  dst=OUT/rel;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)
  files.append(dict(path=rel,kind=kind,size=dst.stat().st_size,sha256=sha(dst)))
 for root,rel,prefix,_ in EXPECTED:add(root/rel,prefix+rel,'server' if root==RT else 'client')
 add(ROOT/'Documentation/WS_RELEASE_AFTER_6E0B0F81_20261207.md','发布说明.md','notes')
 changes='基线提交：'+head+'\n当前分支：'+branch+'\n本包为该提交后最终修复，未执行Git提交。\n\n'+git('diff','--name-status','HEAD')+'\n\n新增客户端实现：InventoryUiActionPatch.h、InventoryUiActionTests.cpp；生成补丁Client/Patches/WS-20261207-InventoryUi与WS-20261207-MountPower，均可能受忽略规则影响。\n本包只带最终运行文件，不带构建库、调试文件、历史实验或部署脚本。\n'
 (AUDIT/'修改记录.txt').write_text(changes,encoding='utf-8-sig');add(AUDIT/'修改记录.txt','修改记录.txt','notes')
 manifest=dict(release=NAME,base_commit=head,branch=branch,server_files=3,client_files=2,
  remote_touched=False,packaging_compiled=False,packaging_restarted_services=False,
  local_runtime_ready_evidence='compat-audit-20261207/mount-pvp/status-after.json',
  acceptance=dict(decompose_confirmation='user reported fixed on v3',riding_new_pvp_rule='local READY; GUI pending',mount_power='configuration checks passed; GUI pending',mochong='focused Lua checks passed; live entry GUI pending'),files=files)
 (OUT/'文件校验.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
 payload=sorted(p for p in OUT.rglob('*') if p.is_file())
 (OUT/'SHA256SUMS.txt').write_text(''.join(sha(p)+'  '+p.relative_to(OUT).as_posix()+'\n' for p in payload),encoding='utf-8')
 payload=sorted(p for p in OUT.rglob('*') if p.is_file())
 with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
  for p in payload:z.write(p,p.relative_to(OUT).as_posix())
 with zipfile.ZipFile(archive) as z:
  assert z.testzip() is None
  assert set(z.namelist())=={p.relative_to(OUT).as_posix() for p in payload}
  for p in payload:assert hashlib.sha256(z.read(p.relative_to(OUT).as_posix())).hexdigest()==sha(p)
 digest=sha(archive);archive.with_suffix('.zip.sha256.txt').write_text(digest+'  '+archive.name+'\n',encoding='ascii')
 delivery=dict(directory=str(OUT),zip=str(archive),zip_sha256=digest,zip_size=archive.stat().st_size,total_files=len(payload),server_files=3,client_files=2,zip_crc_and_all_file_sha256_verified=True,remote_touched=False)
 (AUDIT/'delivery.json').write_text(json.dumps(delivery,ensure_ascii=False,indent=2),encoding='utf-8')
 shutil.copy2(OUT/'文件校验.json',AUDIT/'files.json')
 saved=ROOT/'Documentation/ReleaseManifests';saved.mkdir(exist_ok=True)
 shutil.copy2(AUDIT/'delivery.json',saved/(NAME+'.delivery.json'));shutil.copy2(OUT/'文件校验.json',saved/(NAME+'.files.json'))
 print(json.dumps(delivery,ensure_ascii=False,indent=2))
if __name__=='__main__':main()
