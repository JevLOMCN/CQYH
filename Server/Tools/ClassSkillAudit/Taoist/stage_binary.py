"""Link current GS objects/library into an owned output, never online EXE."""
from pathlib import Path
import argparse,hashlib,json,re,subprocess,time
BASE=Path(__file__).resolve().parent;REPO=BASE.parents[3]
def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path);a=p.parse_args();out=(a.output or BASE/('binary-'+time.strftime('%Y%m%d-%H%M%S'))).resolve();assert out.is_relative_to(BASE.resolve());out.mkdir(exist_ok=False)
    build=REPO/'Server/build/vs2022/NewServer/src/gameserver';tlog=build/'gameserver.dir/Debug/gameserver.tlog/link.command.1.tlog'
    lines=tlog.read_text(encoding='utf-16').splitlines();assert lines[0].startswith('^');args='\n'.join(lines[1:])
    for option,extension in [('OUT','exe'),('PDB','pdb'),('ILK','ilk'),('IMPLIB','lib')]:
        args,n=re.subn('/'+option+r':"[^"]+"',lambda m:'/'+option+':"'+str(out/('gameserver64_d.'+extension))+'"',args,flags=re.I);assert n==1
    assert str(out).lower() in args.lower()
    rsp=out/'gs.rsp';rsp.write_text(args,encoding='utf-16')
    cmd=out/'link.cmd';cmd.write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\nlink.exe @"'+str(rsp)+'"\nexit /b %errorlevel%\n',encoding='ascii')
    result=subprocess.run(['cmd','/c',str(cmd)],cwd=build,capture_output=True);(out/'link.log').write_bytes(result.stdout+result.stderr)
    manifest={'success':result.returncode==0,'exit_code':result.returncode,'input_tlog_sha256':hashlib.sha256(tlog.read_bytes()).hexdigest(),'gameworld_sha256':hashlib.sha256((build.parent/'gameworld/Debug/gameworld_d.lib').read_bytes()).hexdigest(),'output':str(out/'gameserver64_d.exe'),'online_exe_written':False}
    if result.returncode==0:manifest['output_sha256']=hashlib.sha256((out/'gameserver64_d.exe').read_bytes()).hexdigest()
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(json.dumps(manifest));print((result.stdout+result.stderr).decode('gbk',errors='replace'));return result.returncode
if __name__=='__main__':raise SystemExit(main())
