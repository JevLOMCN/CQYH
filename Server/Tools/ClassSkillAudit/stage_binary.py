"""Link the already-built library to an isolated EXE, never the live file."""
from pathlib import Path
import re,sys
repo=Path(__file__).resolve().parents[3]
stage=Path(sys.argv[1]).resolve();assert stage.is_relative_to(Path(r'D:\1.05\compat-audit-20261127'));stage.mkdir(exist_ok=True)
target='gateserver' if '--gate' in sys.argv else 'gameserver'
source=repo/f'Server/build/vs2022/NewServer/src/{target}/{target}.dir/Debug/{target}.tlog/link.command.1.tlog'
lines=source.read_text(encoding='utf-16').splitlines();assert lines[0].startswith('^')
args='\n'.join(lines[1:]);stem=target+'64_d'
# Old CMake link logs specify /PDB but omit /DEBUG, so no PDB is generated.
# Retain matching private symbols for real acceptance/crash diagnostics.
args+='\n/DEBUG:FULL\n/INCREMENTAL:NO'
if '--map' in sys.argv:args+='\n/MAP:"'+str(stage/(target+'.map'))+'"'
for option,ext in [('OUT','exe'),('PDB','pdb'),('ILK','ilk'),('IMPLIB','lib')]:
    args,n=re.subn(r'/'+option+r':"[^"]+"',lambda m:'/'+option+':"'+str(stage/(stem+'.'+ext))+'"',args,flags=re.I);assert n==1
(stage/(target+'.rsp')).write_text(args,encoding='utf-16')
(stage/(target+'.cmd')).write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\nlink.exe @"'+str(stage/(target+'.rsp'))+'"\nexit /b %errorlevel%\n',encoding='ascii')
print(stage/(target+'.cmd'))
