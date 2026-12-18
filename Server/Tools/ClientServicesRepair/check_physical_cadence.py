"""Build production cadence math, runtime gate and real queue-admission branch."""
from pathlib import Path
import json,hashlib
R=Path(__file__).resolve().parents[3];C=Path('D:/1.05/compat-audit-20261207/physical-cadence');C.mkdir(exist_ok=True)
runtime=(R/'Server/NewServer/inc/gameworld/physical_attack_cadence.h').read_text('utf8')
runtime='\n'.join(v for v in runtime.splitlines() if not v.startswith(('#pragma','#include')))
role=(R/'Server/NewServer/src/gameworld/object/role.cpp').read_text('utf8')
a=role.index('    if(cqyh::physical_cadence::Swing(this,poSpell->GetID())',role.index('INT32 CRole::CastSpell('))
b=role.index('    if(QueueWarriorChargeFollowup',a);gate=role[a:b]
char=(R/'Server/NewServer/src/gameworld/object/char_spell.cpp').read_text('utf8')
assert char.index('physical_cadence::Accepted(this,poCastingSpell)')<char.index('_CastSpell(poCastingSpell, nCastTime)')
assert 'physical_cadence::Remaining(this)>0)return TRUE;' in role
assert 'physical_cadence::Remaining(this)==0' in role
assert 'physical_cadence::Forget(this)' in role
pre=r'''
#include <algorithm>
#include <map>
#include <cstdio>
#include <cstdlib>
#include "ws_physical_cadence_policy.h"
using INT32=int;using UINT32=unsigned;using INT64=long long;
constexpr int RATE_MAX=10000,GAME_FPS=16,otRole=0,otNpc=1,spatInvalid=-1,spatPhy=1,spatMag=2,spatStab=4,spatArchery=5,spatTotal=6;
bool IsPhysicalSpellAttack(int type){return type==spatPhy||type==spatStab||type==spatArchery;}
#define CONVERT_TIME(t) (int((long long)(t)*GAME_FPS/1000))
template<class T> T g_Min(T a,T b){return a<b?a:b;}
enum {satAttackType,satAffectedByAtkSpeed,satAffectedByWeaponSpeed,satPrepareTimeMin,satHardTime,satHardTimeAffectedByCharLevel,catAtkSpeed,catExtraHardTime,catAtkSpeedRate};
int s_SpeedTable[]={0,catAtkSpeedRate,catAtkSpeedRate,catAtkSpeedRate,catAtkSpeedRate,catAtkSpeedRate};
struct Config{int BaseWeaponSpeed[4]{10000,10000,10000,10000};int nHardParamA=0,nHardParamB=0,nHardParamC=0,nHardParamD=0;}g_GWConfig;
struct CSpell{int id=1030;int attrs[6]{1,0,0,500,875,1};int GetID(){return id;}int GetAttr(int k){return attrs[k];}};
struct CSpellInstance:CSpell{};
struct CSpellSet{int GetLevel(){return 0;}int GetRuneSlot(){return 0;}};
struct Book{CSpellSet set;CSpellSet* GetSpellSet(int){return &set;}};
struct CSpellConfig{CSpell base;static CSpellConfig& GetInstance(){static CSpellConfig c;return c;}CSpell* FindSpellTemplate(int,int,int){return &base;}CSpell* FindTriggeredSpellTemplate(int,int,int){return &base;}};
struct CCharacter{unsigned id=1;int type=0;int GetObjType(){return type;}unsigned GetObjID(){return id;}};
struct CRole:CCharacter{int cls=0,level=40,attr[9]{},m_nSpellSerial=1;Book book;long long m_dwSpellCacheTimeoutFrm=0;
 struct Cache{int m_nSpellID=0,m_nSpellSerial=0;unsigned m_dwTargetID=0;long long m_llX=0,m_llY=0,m_llZ=0;}m_SpellCache;
 CRole(){attr[catAtkSpeedRate]=10000;}int GetClass(){return cls;}int GetLevel(){return level;}int GetAttr(int k){return attr[k];}int GetWeaponType(){return 1;}Book& GetSpellBook(){return book;}
 int Admit(CSpell* poSpell,CCharacter* poTarget,long long nTargetX,long long nTargetY,long long nTargetZ);
};
struct CGameWorld{long long frame=100;static CGameWorld& GetInstance(){static CGameWorld w;return w;}long long GetGameFrame(){return frame;}};
constexpr int errSuccess=1,errSpellCasting=1281,ContinueCast=42;
int checks=0;void Check(bool b){++checks;if(!b){std::printf("failed %d\n",checks);std::exit(1);}}
'''
body='\nint CRole::Admit(CSpell* poSpell,CCharacter* poTarget,long long nTargetX,long long nTargetY,long long nTargetZ){\n'+gate+'return ContinueCast;\n}\n'
test=r'''
int main(){using namespace cqyh::physical_cadence;
 auto& w=CGameWorld::GetInstance();auto& config=CSpellConfig::GetInstance();
 const int ids[]={1030,1430,1431,1432,1433,1434,1435,1436,1437,1450,1451};
 CRole r;CCharacter target;CSpellInstance cast;w.frame=100;Accepted(&r,&cast);Check(Remaining(&r)==22);
 for(int id:ids){cast.id=id;r.m_nSpellSerial=id;w.frame=101;Check(r.Admit(&cast,&target,1,2,3)==errSuccess);Check(r.m_SpellCache.m_nSpellID==id);Check(r.m_SpellCache.m_nSpellSerial==id);Check(Remaining(&r)==21);}
 r.m_SpellCache.m_nSpellID=1047;cast.id=1434;Check(r.Admit(&cast,&target,1,2,3)==errSpellCasting);Check(r.m_SpellCache.m_nSpellID==1047);
 r.m_SpellCache={};w.frame=122;Check(r.Admit(&cast,&target,1,2,3)==ContinueCast);Accepted(&r,&cast);Check(Remaining(&r)==22);
 w.frame=123;cast.id=1030;Check(r.Admit(&cast,&target,1,2,3)==errSuccess);Check(Remaining(&r)==21);
 Forget(&r);Check(Remaining(&r)==0);Check(Clocks().empty());
 const int classes[]={0,1,2,3,4,5,6};const int roots[]={1030,2530,3000,1530,2041,1200,3200};
 for(int i=0;i<7;++i){r.cls=classes[i];cast.id=roots[i];cast.attrs[0]=1;w.frame=200;Accepted(&r,&cast);Check(Remaining(&r)==22);w.frame=201;Check(r.Admit(&cast,&target,1,2,3)==errSuccess);Forget(&r);r.m_SpellCache={};}
 for(int i=1600;i<=1604;++i)Check(Base(5,i)==1200);Check(Base(5,1607)==1200);
 for(int id:{1038,1042,1047,1930,1933,2045,3201,45871})for(int cls:classes)Check(Base(cls,id)==0);
 r.cls=0;cast.id=1430;cast.attrs[0]=2;Accepted(&r,&cast);Check(Remaining(&r)==0);cast.attrs[0]=1;
 // A real speed increase is retained; this is not a fixed attack-speed cap.
 config.base.attrs[1]=1;r.attr[catAtkSpeedRate]=20000;w.frame=300;Accepted(&r,&cast);Check(Remaining(&r)==10);Forget(&r);
 config.base.attrs[1]=0;config.base.attrs[2]=1;g_GWConfig.BaseWeaponSpeed[1]=7500;Accepted(&r,&cast);Check(Remaining(&r)==16);Forget(&r);
 config.base.attrs[2]=0;g_GWConfig.nHardParamA=1000;g_GWConfig.nHardParamB=1000;g_GWConfig.nHardParamC=25;Accepted(&r,&cast);Check(Remaining(&r)==8);Forget(&r);
 // Keep the native integer truncation at each frame conversion.
 for(int prep=0;prep<20;++prep)for(int hard=0;hard<20;++hard)for(int reduction:{0,100,750,1000}){
  int native=(hard*1000/16-reduction)*16/1000;int expected=(std::max)(1,prep+(std::max)(0,native));Check(Frames(prep,hard,0,16,reduction,true)==expected);
 }
 // Spam alternating base/fire/proc IDs. They still consume one turn each.
 g_GWConfig=Config{};config.base=CSpell{};r=CRole{};r.cls=0;Forget(&r);int accepted=0;long long previous=-100;
 for(int frame=0;frame<1600;++frame){w.frame=frame;for(int id:{1030,1434,1430}){cast.id=id;
  if(r.Admit(&cast,&target,1,2,3)==ContinueCast){Check(frame-previous>=22);previous=frame;Accepted(&r,&cast);++accepted;r.m_SpellCache={};}
 }}Check(accepted==73);Forget(&r);
 Clock c;int a=1,b=2;c.Accept(&a,100,10);Check(c.Remaining(&a,101)==9);Check(c.Remaining(&b,101)==0);Check(c.Remaining(&a,110)==0);
 std::printf("%d production cadence and queue-admission checks passed\n",checks);
}
'''
(C/'cadence-test.cpp').write_text(pre+runtime+body+test,encoding='utf8')
(C/'tests-source.json').write_text(json.dumps({'runtime_sha256':hashlib.sha256((R/'Server/NewServer/inc/gameworld/physical_attack_cadence.h').read_bytes()).hexdigest(),'role_source_sha256':hashlib.sha256((R/'Server/NewServer/src/gameworld/object/role.cpp').read_bytes()).hexdigest(),'scope':'production runtime clock, timing calculation and role queue-admission branch; no WS or GUI claims'},indent=2))
(C/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" -vcvars_ver=14.43 >nul\ncd /d "'+str(C)+'"\ncl /nologo /utf-8 /std:c++20 /EHsc /I"'+str(R/'Server/Common/define')+'" cadence-test.cpp /Fe:cadence-test.exe\nif errorlevel 1 exit /b 1\ncadence-test.exe\nexit /b %errorlevel%\n',encoding='utf8')
print('production cadence test prepared')
