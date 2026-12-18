"""Syntax-check only Taoist translation unit; no shared build/PCH/tlog output."""
from pathlib import Path
import subprocess,json,hashlib,argparse
BASE=Path(__file__).resolve().parent
REPO=BASE.parents[3]
def main():
    import sys
    sys.stdout.reconfigure(errors='backslashreplace')
    parser=argparse.ArgumentParser();parser.add_argument('--source',type=Path);parser.add_argument('--label',default='isolated');opt=parser.parse_args()
    assert all(c.isalnum() or c in '-_' for c in opt.label)
    out=BASE/opt.label;out.mkdir(exist_ok=True)
    includes=['Server/NewServer/src/gameworld','Server/Common/define','Server/Common/fusion/inc','Server/Common/message','Server/NewServer/inc','Server/NewServer/inc/net','Server/NewServer/inc/gameworld','Server/NewServer/inc/baselib','Server/NewServer/3rd/lua/src','Server/NewServer/3rd/lua/include','Server/NewServer/3rd/zlib','Server/NewServer/3rd/gpk/Include','Server/NewServer/3rd/sol2/include']
    source=opt.source.resolve() if opt.source else REPO/'Server/NewServer/src/gameworld/object/taoist_skills.cpp'
    assert source.is_relative_to(BASE) or source==REPO/'Server/NewServer/src/gameworld/object/taoist_skills.cpp','Only owned copies or Taoist module'
    args=['/nologo','/Zs','/Y-','/W1','/EHsc','/GR-','/std:c++latest','/permissive-','/source-charset:utf-8','/execution-charset:gbk','/bigobj','/DWIN32','/DWIN64','/D_MBCS','/D_HAS_EXCEPTIONS=1','/D_CRT_SECURE_NO_DEPRECATE','/DWIN32_LEAN_AND_MEAN','/DNOMINMAX']
    args += ['/I"'+str(REPO/p)+'"' for p in includes]
    args += ['/FI"'+str(REPO/'Server/NewServer/inc/gameworld/taoist_skills.h')+'"']
    args += ['/Fd"'+str(out/'taoist.pdb')+'"','"'+str(source)+'"']
    (out/'syntax.rsp').write_text('\n'.join(args),encoding='utf-8')
    vcvars=Path(r'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
    bat=out/'syntax.cmd'
    bat.write_text('@echo off\ncall "'+str(vcvars)+'" -vcvars_ver=14.43 >nul\nif errorlevel 1 exit /b %errorlevel%\ncl @"'+str(out/'syntax.rsp')+'"\nexit /b %errorlevel%\n',encoding='utf-8')
    result=subprocess.run(['cmd','/c',str(bat)],cwd=out,capture_output=True)
    (out/'syntax.log').write_bytes(result.stdout+result.stderr)
    report={'success':result.returncode==0,'exit_code':result.returncode,'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'syntax_only':True,'shared_build':False,'ws_verified':False}
    (out/'result.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(json.dumps(report));print((result.stdout+result.stderr).decode('gbk',errors='replace'))
    return result.returncode
if __name__=='__main__':raise SystemExit(main())
