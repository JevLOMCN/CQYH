from pathlib import Path
import subprocess,json,hashlib
BASE=Path(__file__).resolve().parent;out=BASE/'isolated-domain-policy';out.mkdir(exist_ok=True)
vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
source=BASE/'test_domain_runes_policy.cpp';exe=out/'policy.exe'
cmd=out/'run.cmd';cmd.write_text(f'@echo off\ncall "{vc}" -vcvars_ver=14.43 >nul\nif errorlevel 1 exit /b %errorlevel%\ncl /nologo /EHsc /std:c++17 /Fe"{exe}" /Fo"{out}/policy.obj" "{source}"\nif errorlevel 1 exit /b %errorlevel%\n"{exe}"\nexit /b %errorlevel%\n',encoding='utf-8')
result=subprocess.run(['cmd','/c',str(cmd)],cwd=out,capture_output=True)
(out/'test.log').write_bytes(result.stdout+result.stderr)
report={'success':result.returncode==0,'exit_code':result.returncode,'production_policy_sha256':hashlib.sha256((BASE/'domain_runes_policy.inc').read_bytes()).hexdigest(),'shared_build':False,'ws_verified':False,'scope':'Real production pure policy: both-family gate, exact owner attack IDs, Beast-only minimal3108, parent/removal negative, rank bounds and natural area probability boundaries.'}
(out/'result.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report));raise SystemExit(result.returncode)
