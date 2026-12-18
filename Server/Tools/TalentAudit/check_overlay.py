"""Syntax-check proposed integration in a private overlay without touching shared sources."""
from pathlib import Path
import sys,subprocess,json,shutil
repo=Path(__file__).resolve().parents[3];root=Path(sys.argv[1]);overlay=root/'integration/overlay';out=root/'overlay-syntax';out.mkdir(parents=True,exist_ok=True)
inc=overlay/'Server/NewServer/inc/gameworld';inc.mkdir(parents=True,exist_ok=True)
patched={Path(r['file']).name for r in json.loads((root/'integration/public-inputs.json').read_text(encoding='utf-8')) if '/inc/gameworld/' in r['file']}
# Relative includes inside native headers must resolve to the same private
# header tree. Mixing original and patched role.h would invalidate the check.
for file in (repo/'Server/NewServer/inc/gameworld').rglob('*'):
 if not file.is_file():continue
 target=inc/file.relative_to(repo/'Server/NewServer/inc/gameworld');target.parent.mkdir(parents=True,exist_ok=True)
 if file.name not in patched:shutil.copy2(file,target)
candidate=Path(__file__).resolve().parent/'candidate'
for name in ['ws_talent_runtime.h','ws_talent_policy.h','ws_talent_data.inc','ws_talent_effect_policy.h','ws_talent_effect_data.inc']:shutil.copy2(candidate/name,inc/name)
old=Path('D:/1.05/compat-audit-20261127/commerce-audit-20261130/syntax-reviewed/gameworld-stall.rsp').read_text(encoding='utf-16');args=old.rsplit('"',2)[0]
args='/I"'+str(inc)+'" '+args
for name,folder in [('ws_talent_runtime.cpp','object'),('ws_talent_handler.cpp','message')]:
 target=overlay/f'Server/NewServer/src/gameworld/{folder}'/name;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(candidate/name,target)
sources=list(overlay.glob('Server/NewServer/src/gameworld/**/*.cpp'));results=[]
for file in sources:
 label=file.stem;rsp=out/(label+'.rsp');rsp.write_text(args+'"'+str(file)+'"',encoding='utf-16');cmd=out/(label+'.cmd');cmd.write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\ncl @"'+str(rsp)+'"\nexit /b %errorlevel%\n',encoding='ascii')
 p=subprocess.run(['cmd.exe','/c',str(cmd)],cwd=repo/'Server/build/vs2022/NewServer/src/gameworld',capture_output=True);(out/(label+'.log')).write_bytes(p.stdout+p.stderr);results.append({'file':str(file),'exit':p.returncode,'private_overlay':True});print(label,p.returncode,flush=True)
(out/'results.json').write_text(json.dumps(results,indent=2),encoding='utf-8');sys.exit(1 if any(r['exit'] for r in results) else 0)
