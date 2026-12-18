"""Prepare isolated links from actual production link tlogs, including new module objects."""
from pathlib import Path
import re,sys
repo=Path(__file__).resolve().parents[3];stage=Path(sys.argv[1]).resolve()
assert stage.is_relative_to(Path('D:/1.05/compat-audit-20261127'));stage.mkdir(parents=True,exist_ok=True)
for target in ['gameserver','gateserver','manageserver']:
 build=repo/f'Server/build/vs2022/NewServer/src/{target}'
 source=build/f'{target}.dir/Debug/{target}.tlog/link.command.1.tlog'
 lines=source.read_text(encoding='utf-16').splitlines();assert lines[0].startswith('^')
 args='\n'.join(lines[1:])+'\n/DEBUG:FULL\n/INCREMENTAL:NO';stem=target+'64_d'
 for option,ext in [('OUT','exe'),('PDB','pdb'),('ILK','ilk'),('IMPLIB','lib')]:
  args,n=re.subn(r'/'+option+r':"[^"]+"',lambda m:'/'+option+':"'+str(stage/(stem+'.'+ext))+'"',args,flags=re.I);assert n==1,(target,option,n)
 # ClCompile does not regenerate a link tlog. Include the newly added module
 # explicitly when the previous successful link predates CMake registration.
 modules={'gateserver':['ws_commerce_protocol.obj','ws_talent_protocol.obj'],'manageserver':['ws_gmm.obj']}.get(target,[])
 for module in modules:
  if not re.search(r'[/\\]'+re.escape(module)+r'"',args,re.I):
   obj=build/f'{target}.dir/Debug'/module;assert obj.is_file(),obj;args+='\n"'+str(obj)+'"'
 (stage/(target+'.rsp')).write_text(args,encoding='utf-16')
 (stage/(target+'.cmd')).write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\ncd /d "'+str(build)+'"\nlink.exe @"'+str(stage/(target+'.rsp'))+'"\nexit /b %errorlevel%\n',encoding='ascii')
 print(stage/(target+'.cmd'))
