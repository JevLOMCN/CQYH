import sys
from pathlib import Path
import re,struct,json
R=Path('D:/1.05/1.05CQYH/CQYH');C=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).parent
header=(R/'Server/NewServer/inc/gameworld/drop.h').read_text(encoding='utf-8-sig');start=header.index('bool CanAutoPick(');a=header.index('{',start);depth=1;b=a+1
while depth:depth+=(header[b]=='{')-(header[b]=='}');b+=1
method=header[start:b]
code='''#include <cassert>
#include <set>
#include <cstdio>
using UINT32=unsigned;
#include "ws_battle_policy.h"
struct Drop {enum State {DS_INVALID,DS_PROTECT,DS_PUBLIC,DS_PLAYER};State m_state;std::set<unsigned> m_owners;bool IsOwner(unsigned role)const{return m_owners.count(role)!=0;}
'''+method+''';};
int main(){int checks=0;using namespace cqyh::battle;
for(bool priority:{false,true})for(bool valuable:{false,true})for(bool bestValuable:{false,true}){
 bool chosen=PreferLoot(priority,valuable,bestValuable,100,4,1,5);
 assert(chosen==(priority&&valuable&&!bestValuable));++checks;
 assert(PreferLoot(priority,valuable,bestValuable,1,4,100,5)==(!priority||valuable||!bestValuable));++checks;
}
unsigned char p[25]={9,1,1,10,0};p[17]=10;
for(unsigned flags=0;flags<16;++flags){p[20]=(flags&1)!=0;p[21]=(flags&2)!=0;p[22]=(flags&4)!=0;p[23]=(flags&8)!=0;Options o;assert(Decode(p,25,o));assert(o.fightFirst==bool(flags&1)&&o.ownLoot==bool(flags&2)&&o.noSteal==bool(flags&4)&&o.valuableFirst==bool(flags&8));++checks;}
for(bool mine:{false,true})for(bool ownOnly:{false,true})for(auto state:{Drop::DS_INVALID,Drop::DS_PROTECT,Drop::DS_PUBLIC,Drop::DS_PLAYER}){
 Drop d{state,{mine?7u:8u}};bool allowed=state!=Drop::DS_INVALID&&(state!=Drop::DS_PROTECT||mine)&&(!ownOnly||mine);assert(d.CanAutoPick(7,ownOnly)==allowed);++checks;
}
Drop nobody{Drop::DS_PUBLIC,{}};assert(nobody.CanAutoPick(7,true));++checks;
std::printf("BATTLE_POLICY_OWNERSHIP_CHECKS=%d\\n",checks);
}
'''
(C/'policy-test.cpp').write_text(code,encoding='utf-8')
vc='call "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" -vcvars_ver=14.43 >nul\n'
(C/'checks.cmd').write_text('@echo off\n'+vc+'cd /d "'+str(C)+'"\ncl /nologo /MD /std:c++latest /EHsc /I"'+str(R/'Server/NewServer/inc/gameworld')+'" policy-test.cpp /Fe:policy-test.exe\nif errorlevel 1 exit /b 1\npolicy-test.exe\n',encoding='utf-8')
# MDF production-format checks live in mount_checks.py; the integer preceding
# each string is nXType, never the literal parameter value.
