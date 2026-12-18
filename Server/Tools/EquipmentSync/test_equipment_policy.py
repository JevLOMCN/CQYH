"""Compile production attack policy/enums; verify production equipment field bindings."""
from pathlib import Path
import re,subprocess
ROOT=Path(__file__).resolve().parents[3]
OUT=Path(r'D:\1.05\compat-audit-20261127\equipment-sync-20261130\policy-test');OUT.mkdir(exist_ok=True)
def enum(path,name):
    s=(ROOT/path).read_text(encoding='utf-8-sig');return re.search(r'enum '+name+r'\s*\{.*?\};',s,re.S).group()
policy=(ROOT/'Server/NewServer/src/gameworld/attribute/ws_class_attack_policy.h').read_text(encoding='utf-8')
policy='\n'.join(l for l in policy.splitlines() if not l.startswith('#'))
header=(ROOT/'Server/Common/fusion/inc/item_data.h').read_text(encoding='utf-8-sig')
fixed=re.search(r'static const INT16 FixAttrTable\[\]\s*=\s*\{.*?\};',header,re.S).group().replace('INT16','int')
loader=(ROOT/'Server/Common/fusion/src/data/item_data.cpp').read_text(encoding='utf-8-sig')
fields=dict((int(i),name) for name,i in re.findall(r'READ_INT\("([^"]+)", m_nFixAttr\[(\d+)\]\)',loader))
expected=['PhyAtk','MaxPhyAtk','MagAtk','MaxMagAtk','TaoAtk','MaxTaoAtk','PhyDef','MaxPhyDef','MagDef','MaxMagDef','MaxHp','MaxMp','Accurate','Agility','AtkSpeed','MagDodge','StabAtk','MaxStabAtk','ArcheryAtk','MaxArcheryAtk']
assert [fields[i] for i in range(20)]==expected,fields
for f in ('Stab','Archery'):assert f'READ_INT("RequireMax{f}Atk", m_nRequireMax{f}Atk);' in loader
source='#include <cassert>\n#include <cstdio>\n'+enum('Server/Common/define/char_def.h','CHAR_CLASS_TYPE')+enum('Server/Common/define/spell_def.h','SPELL_ATTACK_TYPE')+enum('Server/Common/define/attribute_def.h','CHAR_ATTR_TYPE')+fixed+policy+"""
int main(){
 int expected[]={spatPhy,spatMag,spatStab,spatArchery,spatTao,spatPhy,spatMag};int checks=0;
 for(int cls=0;cls<clsPlayerTotal;++cls)for(int type=-1;type<=spatTotal;++type){
  int actual=WsClassAttackPolicy::SourceType(cls,type,true);
  int want=(type>spatNone&&type<spatTotal&&(cls==clsRogue||cls==clsArcher||cls==clsSpear||cls==clsSorcerer))?expected[cls]:type;
  assert(actual==want);assert(WsClassAttackPolicy::SourceType(cls,type,false)==type);checks+=2;
 }
 assert(sizeof(FixAttrTable)/sizeof(int)==20);
 assert(FixAttrTable[0]==catPhyAtk&&FixAttrTable[6]==catPhyDef&&FixAttrTable[15]==catMagDodge);
 assert(FixAttrTable[16]==catStabAtk&&FixAttrTable[17]==catMaxStabAtk&&FixAttrTable[18]==catArcheryAtk&&FixAttrTable[19]==catMaxArcheryAtk);
 std::printf("%d production class-policy checks and20 loader/fixed-attribute bindings passed\\n",checks);
}
"""
(OUT/'test.cpp').write_text(source,encoding='utf-8')
(OUT/'run.cmd').write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\ncl /nologo /std:c++20 /EHsc /Fo"'+str(OUT/'test.obj')+'" /Fe"'+str(OUT/'test.exe')+'" "'+str(OUT/'test.cpp')+'"\nif errorlevel 1 exit /b 1\n"'+str(OUT/'test.exe')+'"\n',encoding='ascii')
subprocess.run(['cmd.exe','/c',str(OUT/'run.cmd')],check=True,cwd=OUT)
