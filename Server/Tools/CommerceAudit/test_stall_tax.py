"""Compile the actual production tax expression into a private arithmetic regression."""
from pathlib import Path
import sys,re,subprocess,json
repo=Path(__file__).resolve().parents[3];out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
source=(repo/'Server/NewServer/src/gameworld/item/stall.cpp').read_text(encoding='utf-8-sig')
expression=re.search(r'const INT32 total_tax = ([^;]+);',source).group(1)
cpp='#include <cassert>\n#include <cstdint>\n#include <iostream>\nusing INT32=int32_t;using INT64=int64_t;\nint main(){unsigned tested=0;for(INT64 wide_cost:{INT64(1),INT64(100),INT64(5000000),INT64(2000000000)})for(INT32 tax:{0,500,1000,2000,10000}){const INT32 total_tax='+expression+';assert(total_tax==(wide_cost*tax+9999)/10000);assert(total_tax>=0&&total_tax<=wide_cost);++tested;}std::cout<<"PASS production stall tax cases="<<tested<<"\\n";}\n'
(out/'stall-tax.cpp').write_text(cpp,encoding='ascii')
cmd=out/'stall-tax.cmd';cmd.write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\ncl /nologo /MDd /Od /EHsc stall-tax.cpp /Fe:stall-tax.exe\nif errorlevel 1 exit /b %errorlevel%\nstall-tax.exe\nexit /b %errorlevel%\n',encoding='ascii')
p=subprocess.run(['cmd.exe','/c',str(cmd)],cwd=out,capture_output=True);(out/'stall-tax.log').write_bytes(p.stdout+p.stderr)
(out/'stall-tax-result.json').write_text(json.dumps({'source_expression':expression,'exit':p.returncode,'live_trade_verified':False},indent=2),encoding='utf-8');print(p.stdout.decode('gbk',errors='replace'));sys.exit(p.returncode)
