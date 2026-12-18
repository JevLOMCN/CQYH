"""Compile production SetX, mount damage assembly and tagged-damage handling."""
from pathlib import Path
import re,json,hashlib
R=Path(__file__).resolve().parents[3];C=Path('D:/1.05/compat-audit-20261207/dragon-ice');C.mkdir(parents=True,exist_ok=True)
s=(R/'Server/NewServer/src/gameworld/object/mount_runtime.inc').read_text('utf8')
inline=(R/'Server/NewServer/inc/gameworld/spell_inl.h').read_text('utf8')
setter=inline[inline.index('inline void CSpell::SetX('):inline.index('\n}',inline.index('inline void CSpell::SetX('))+2]
damage=s[s.index('bool Damage('):s.index('\nvoid Ground(')]
outgoing=s[s.index('bool ExtendedOutgoing('):s.index('\nvoid ExtendedTick(')]
ground=s[s.index('void Ground('):s.index('\nbool Effective(')]
params='\n'.join(line for line in ground.splitlines() if 'copy.SetX(' in line)
pre=r'''
#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
using INT32=int;using INT64=long long;
#define LOG_PROCESS_ERROR(x) do{if(!(x))goto Exit0;}while(0)
constexpr int MAX_EX_PARAM_COUNT=16,GRID_WIDTH=131072,POINT_PER_CM=1024;
constexpr int errSuccess=1,spctPassive=2,spltObject=1,spatMag=2,spjtDirectly=1,otRole=0,otNpc=1,sprtSingle=11,sptrEnemy=2;
enum {satCastType,satLockType,satAttackType,satJudgeType,satTargetObjType,satTargetRelationship,satRangeType,satMaxTargetCount,satMaxDistance,satMaxGrids,satOnCast,satBeforeEffect,satAfterEffect,satSelfCoolDown,satEventCoolDown,satIgnoreDefense};
constexpr int MountNodeSingleDamage=18793,MountDamageSignature=5066324;
struct ExtraParam{int m_nX[16]{};};
struct CSpell{ExtraParam m_Param;void SetX(int,int);};
struct CSpellCopy:CSpell{void SetAttr(int,int){};};
struct Base{void CopyTo(CSpellCopy* c){*c=CSpellCopy{};}};
struct CSpellConfig{Base b;bool enabled=true;static CSpellConfig& GetInstance(){static CSpellConfig c;return c;}Base* FindTriggeredSpellTemplate(int,int,int){return enabled?&b:nullptr;}};
struct CCharacter{bool dead=false;int scene=1;bool IsDead(){return dead;}int GetScene(){return scene;}int GetX(){return 1;}int GetY(){return 2;}int GetZ(){return 3;}int GetObjType(){return otNpc;}int GetHostID(){return 0;}};
struct CRole:CCharacter{bool allowed=true;int calls=0,result=1;CSpellCopy last;bool CanAttack(CCharacter*){return allowed;}int CastInstantSpell(CRole*,CSpellCopy* copy,CCharacter*,int,int,int){last=*copy;++calls;return result;}};
struct CGameWorld{static CGameWorld& GetInstance(){static CGameWorld w;return w;}CRole* FindValidRole(int){return nullptr;}};
struct CBullet{ExtraParam p;int value=0;ExtraParam* GetSpellExParam(){return &p;}int GetCasterID(){return 0;}CCharacter* GetTarget(){return nullptr;}int GetEffectValue(){return value;}void SetEffectValue(int n){value=n;}};
bool Find(CRole*,int){return false;}
int checks=0;void Check(bool b){++checks;if(!b){std::printf("FAILED at check %d\n",checks);std::exit(1);}}
'''
test=r'''
int main(){
 for(int amount:{0,1,8,20,300,INT_MAX}){
  CRole r;CCharacter t;Check(Damage(&r,&t,45956,amount));Check(r.calls==1);
  Check(r.last.m_Param.m_nX[0]==amount);Check(r.last.m_Param.m_nX[3]==MountDamageSignature);
  Check(r.last.m_Param.m_nX[4]==0);CBullet b;b.p=r.last.m_Param;Check(ExtendedOutgoing(&b));Check(b.value==amount);
 }
 {CRole r;CCharacter t;t.dead=true;Check(!Damage(&r,&t,45956,20));Check(!r.calls);}
 {CRole r;CCharacter t;r.allowed=false;Check(!Damage(&r,&t,45956,20));Check(!r.calls);}
 {CRole r;CCharacter t;t.scene=2;Check(!Damage(&r,&t,45956,20));Check(!r.calls);}
 {CRole r;CCharacter t;r.result=0;Check(!Damage(&r,&t,45956,20));}
 {CRole r;CCharacter t;CSpellConfig::GetInstance().enabled=false;Check(!Damage(&r,&t,45956,20));Check(!r.calls);CSpellConfig::GetInstance().enabled=true;}
 {CBullet b;b.p.m_nX[0]=-5;b.p.m_nX[3]=MountDamageSignature;Check(ExtendedOutgoing(&b));Check(b.value==0);}
 {CSpellCopy copy;int amount=15,fieldID=45882;GROUND_PARAMS
  Check(copy.m_Param.m_nX[0]==15);Check(copy.m_Param.m_nX[1]==45882);Check(copy.m_Param.m_nX[3]==MountDamageSignature);
 }
 std::printf("%d production mount parameter and fixed-damage checks passed\n",checks);
}
'''.replace('GROUND_PARAMS',params)
source=pre+setter+'\n'+damage+'\n'+outgoing+'\n'+test
(C/'damage-params.cpp').write_text(source,encoding='utf8')
# Keep a counterexample built from the previous erroneous caller, using the
# same real SetX implementation and exact same assertions.
old=source.replace('copy.SetX(0,amount);copy.SetX(3,MountDamageSignature);','copy.SetX(1,amount);copy.SetX(4,MountDamageSignature);')
assert old!=source;(C/'damage-params-old.cpp').write_text(old,encoding='utf8')
(C/'params-source.json').write_text(json.dumps({'source_sha256':hashlib.sha256((R/'Server/NewServer/src/gameworld/object/mount_runtime.inc').read_bytes()).hexdigest(),'scope':'production SetX/Damage/ExtendedOutgoing, native call-capture fixture; not WS/HP gameplay validation'},indent=2))
(C/'params.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" -vcvars_ver=14.43 >nul\ncd /d "'+str(C)+'"\ncl /nologo /utf-8 /std:c++20 /EHsc damage-params.cpp /Fe:damage-params.exe\nif errorlevel 1 exit /b 1\ndamage-params.exe\nif errorlevel 1 exit /b 1\ncl /nologo /utf-8 /std:c++20 /EHsc damage-params-old.cpp /Fe:damage-params-old.exe\nif errorlevel 1 exit /b 1\ndamage-params-old.exe\nif not errorlevel 1 exit /b 1\necho Previous parameter offset rejected as expected\nexit /b 0\n',encoding='utf8')
print('production parameter regression prepared')
