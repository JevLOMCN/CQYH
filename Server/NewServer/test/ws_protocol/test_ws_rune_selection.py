"""Compile the production rune selector with deterministic random draws."""
from pathlib import Path
import subprocess
repo=Path(__file__).resolve().parents[3]
source=(repo/'NewServer/src/gameworld/item/item_mgr.cpp').read_text(encoding='utf-8-sig')
start=source.index('UINT16 CItemMgr::_GenerateRuneID(')
end=source.index('// ========== Custom code begins',start)
out=repo.parents[2]/'compat-audit-20261127/rune-selection-test-20261129';out.mkdir(exist_ok=True)
prefix=r'''
#include <cassert>
#include <vector>
#include <cstdio>
using INT32=int;using UINT32=unsigned;using UINT16=unsigned short;
constexpr bool FALSE=false;
enum{clsRogue=2,clsArcher=3,clsSpear=5,clsSorcerer=6,clsPlayerTotal=7};
#define LOG_PROCESS_ERROR(x) do{if(!(x))return 0;}while(0)
unsigned draw=0,calls=0;
unsigned g_Random(unsigned bound){assert(bound>0);++calls;assert(draw<bound);return draw;}
struct RUNE_DATA{int nRuneID,nLevel,nGroup;unsigned dwWeight[6][3]{};};
struct CItemMgr{std::vector<const RUNE_DATA*>m_vec_rune_data[7];UINT16 _GenerateRuneID(INT32,INT32,INT32);};
'''
tests=r'''
int main(){
 CItemMgr m;RUNE_DATA a{32011,10,1},b{32012,20,1},future{32013,70,1},locked{32014,10,2};
 m.m_vec_rune_data[6]={&a,&b,&future,&locked};
 draw=0;assert(m._GenerateRuneID(6,60,1)==32011);draw=1;assert(m._GenerateRuneID(6,60,1)==32012);
 draw=0;assert(m._GenerateRuneID(6,10,1)==32011);assert(!m._GenerateRuneID(6,9,1));
 m.m_vec_rune_data[0]={&a,&b};assert(!m._GenerateRuneID(0,60,1));
 for(int cls : {2,3,5}){m.m_vec_rune_data[cls]={&a,&b,&future,&locked};draw=0;assert(m._GenerateRuneID(cls,60,1)==32011);draw=1;assert(m._GenerateRuneID(cls,60,1)==32012);assert(!m._GenerateRuneID(cls,9,1));}
 a.dwWeight[0][0]=2;b.dwWeight[0][0]=3;
 for(draw=0;draw<5;++draw)assert(m._GenerateRuneID(6,60,1)==(draw<2?32011:32012));
 draw=2;assert(m._GenerateRuneID(0,60,1)==32012);
 assert(!m._GenerateRuneID(-1,60,1)&&!m._GenerateRuneID(7,60,1));
 std::puts("Production rune selector passed: four equal zero-weight class pools, level/group gates, unchanged positive weights and other classes");
}
'''
(out/'test.cpp').write_text(prefix+source[start:end]+tests,encoding='utf-8')
command='@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\ncl /nologo /std:c++20 /EHsc /Fe:"'+str(out/'test.exe')+'" /Fo:"'+str(out/'test.obj')+'" "'+str(out/'test.cpp')+'"\nif errorlevel 1 exit /b 1\n"'+str(out/'test.exe')+'"\n'
(out/'test.cmd').write_text(command,encoding='ascii')
subprocess.run(['cmd.exe','/c',str(out/'test.cmd')],check=True,cwd=out)
