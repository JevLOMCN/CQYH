from pathlib import Path
import re
b=Path(r'D:\1.05\1.05CQYH\CQYH\Server\build\release-publish-20261201-v2')
a=Path(__file__).parent;stage=a/'stage';old=a.parent/'privilege-align/stage';wd=b/'NewServer/src/gameworld'
lines=(wd/'gameworld.dir/Release/gameworld.tlog/CL.command.1.tlog').read_text('utf16').splitlines()
cmds=[lines[i+1] for i,x in enumerate(lines[:-1]) if x.startswith('^') and x.endswith('\\WS_PRIVILEGE_RUNTIME.CPP')]
assert len(cmds)==1
cmd=re.sub(r'/Yu"[^"]+"','/Y-',cmds[0])
for flag,ext in [('Fo','obj'),('Fd','pdb')]:
 cmd=re.sub('/'+flag+r'"[^"]+"',lambda m:'/'+flag+'"'+(stage/('ws_privilege_runtime.'+ext)).as_posix()+'"',cmd)
(stage/'compile.rsp').write_text(cmd,encoding='utf8')
cmd=(old/'world-lib.rsp').read_text('utf8')
cmd=re.sub(r'/OUT:"[^"]+"',lambda m:'/OUT:"'+(stage/'gameworld.lib').as_posix()+'"',cmd,flags=re.I)
prior=(a.parent/'f12-basic/stage/ws_privilege_runtime.obj').as_posix()
assert cmd.count(prior)==1
cmd=cmd.replace(prior,(stage/'ws_privilege_runtime.obj').as_posix())
(stage/'world-lib.rsp').write_text(cmd,encoding='utf8')
cmd=(old/'gameserver-link.rsp').read_text('utf8').replace((old/'gameworld.lib').as_posix(),(stage/'gameworld.lib').as_posix()).replace((old/'gameserver64.').as_posix(),(stage/'gameserver64.').as_posix())
(stage/'gameserver-link.rsp').write_text(cmd,encoding='utf8')
steps=['@echo off','call "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul','if errorlevel 1 exit /b 1',f'cd /d "{wd}"',f'cl @"{stage/"compile.rsp"}"','if errorlevel 1 exit /b 1',f'lib @"{stage/"world-lib.rsp"}"','if errorlevel 1 exit /b 1',f'cd /d "{b/"NewServer/src/gameserver"}"',f'link @"{stage/"gameserver-link.rsp"}"','if errorlevel 1 exit /b 1']
(stage/'build.cmd').write_text('\n'.join(steps)+'\n',encoding='ascii')
