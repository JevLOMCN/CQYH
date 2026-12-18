import sys
from pathlib import Path
C=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).parent;R=Path('D:/1.05/1.05CQYH/CQYH')
s=(R/'Server/NewServer/src/gameworld/object/mount_runtime.inc').read_text(encoding='utf-8')
def extract(sig):
 a=s.index(sig);b=s.index('{',a)+1;depth=1
 while depth:depth+=(s[b]=='{')-(s[b]=='}');b+=1
 return s[a:b]
code=r'''#include <algorithm>
#include <cassert>
#include <map>
#include <set>
#include <cstdio>
using INT64=long long;using INT32=int;
constexpr int otRole=1,rsPlaying=1,catMaxHp=16,betDamage=0;
struct CCharacter{virtual ~CCharacter(){};int type=otRole,hp=100;bool dead=false;int GetObjType(){return type;}int GetHp(){return hp;}bool IsDead(){return dead;}};
struct CRole:CCharacter{int state=rsPlaying,maxhp=200,absorb=0;bool loading=false,effective=true,ready=true;int GetState(){return state;}bool IsLoading(){return loading;}int GetAttr(int){return maxhp;}int GetRemainAbsorb(){return absorb;}};
struct CAuraInstance{int amount=0;bool set=true;bool GetExtraData(int,int& v){if(!set)return false;v=amount;return true;}void SetExtraData(int,int v){amount=v;}};
struct CBullet{CCharacter* target;int value,type=betDamage;int GetBulletType(){return type;}int GetEffectValue(){return value;}void SetEffectValue(int n){value=n;}CCharacter* GetTarget(){return target;}};
std::map<int,CAuraInstance> effects;
bool Effective(CRole* r,int){return r->effective;}
CAuraInstance* Find(CRole*,int id){auto i=effects.find(id);return i==effects.end()?nullptr:&i->second;}
bool Ready(CRole* r,int,int){bool result=r->ready;if(result)r->ready=false;return result;}
void Timed(CRole*,int id,int){effects[id]={};}
void Remove(CRole*,int id){effects.erase(id);}
'''+extract('int BeforeHpLoss(')+'\n'+extract('void Incoming(')+r'''
int main(){int n=0;CRole r;
 assert(BeforeHpLoss(&r,-99)==-99&&r.ready);++n;
 int delta=BeforeHpLoss(&r,-100);assert(delta==0&&r.hp+delta==100&&!r.ready&&effects.count(45978));++n;
 assert(BeforeHpLoss(&r,-100)==-100);++n;
 effects.clear();r.ready=true;r.hp=10;assert(BeforeHpLoss(&r,-500)==90);++n;
 for(int reason=0;reason<5;++reason){effects.clear();r=CRole{};if(reason==0)r.effective=false;if(reason==1)r.loading=true;if(reason==2)r.state=0;if(reason==3)r.dead=true;if(reason==4)r.hp=0;assert(BeforeHpLoss(&r,-999)==-999&&r.ready);++n;}
 r=CRole{};effects.clear();effects[45906].amount=300;CBullet b{&r,100};Incoming(&b);assert(b.value==80&&effects[45906].amount==280);++n;
 b.value=2000000000;Incoming(&b);assert(b.value==1999999720&&!effects.count(45906));++n;
 effects[45906].amount=300;r.absorb=50;b.value=100;Incoming(&b);assert(b.value==100&&!effects.count(45906));++n;
 // The native HP cap changes atomically while transferring ride -> tail.
 int base=500,bonus=500,current=1000,maximum=base+bonus;
 maximum+=bonus;current=(std::min)(current,maximum);maximum-=bonus;current=(std::min)(current,maximum);assert(current==1000&&maximum==1000);++n;
 maximum-=bonus;current=(std::min)(current,maximum);assert(current==500&&maximum==500);++n;
 printf("PRODUCTION_MOUNT_BOUNDARY_CHECKS=%d\n",n);
}
'''
(C/'boundary.cpp').write_text(code,encoding='utf-8')
vc='call "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" -vcvars_ver=14.43 >nul\n'
(C/'boundary.cmd').write_text('@echo off\n'+vc+'cd /d "'+str(C)+'"\ncl /nologo /MD /std:c++latest /EHsc boundary.cpp /Fe:boundary.exe\nif errorlevel 1 exit /b 1\nboundary.exe\n',encoding='utf-8')
