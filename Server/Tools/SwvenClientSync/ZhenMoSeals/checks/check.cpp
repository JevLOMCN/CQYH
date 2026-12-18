#include <cstdio>
#include <cstdlib>
#include <climits>
#include "D:/1.05/1.05CQYH/CQYH/Server/NewServer/inc/gameworld/ws_zhenmo_policy.h"
#include "D:/1.05/1.05CQYH/CQYH/Server/NewServer/inc/gameworld/ws_talent_effect_policy.h"
int main(){using namespace cqyh::talent;using namespace zhenmo;int n=0;auto check=[&](bool x){++n;if(!x){printf("FAIL %d\n",n);exit(1);}};
for(int q=0;q<=9;q++){check(Ordinary(true,false,true,q)==(q>=1&&q<=7));check(!Ordinary(true,true,true,q));check(!Ordinary(false,false,true,q));check(!Ordinary(true,false,false,q));check(Boss(true,false,q)==(q==8));check(!Boss(true,true,q));check(!Boss(false,false,q));}
for(int level=0;level<=30;level++){check(OrdinaryMaximum(level,false)==level);check(OrdinaryMaximum(level,true)==level+10);}check(OrdinaryMaximum(30,true)==40);
for(int damage=0;damage<=1000;++damage){check(BossDamage(damage,true)==damage*110/100);check(BossDamage(damage,false)==damage);}check(BossDamage(INT_MAX,true)==INT_MAX);check(BossDamage(0,true)==0);
for(int flags=0;flags<64;++flags){bool selected=flags&1,eligible=flags&2,alive=flags&4,positive=flags&8,active=flags&16,cd=flags&32;check(TriggerStar(selected,eligible,alive,positive?100:0,active,cd)==(selected&&eligible&&alive&&positive&&!active&&!cd));}
check(StarDurationMs==10000&&StarCooldownMs==120000&&StarResistance==500);check(ResistanceAdjusted(10000,StarResistance)==9500);check(ResistanceAdjusted(10000,210+StarResistance)==9290);check(ResistanceAdjusted(10000,210)==9790);
for(int cls=0;cls<7;cls++){State s;check(s.Activate(2047,46)==Result::Ok);check(s.Select(6,46,cls,0)==Result::SealLevel);for(int level=1;level<30;level++){while(s.Get(6).experience<State::CostAt(6,level).experience)check(s.Inject(6,46,0,[](int,int){return true;})==Result::Ok);check(s.Upgrade(6,46,[](int,int){return true;})==Result::Ok);}for(int seal=0;seal<3;seal++){check(s.Select(6,46,cls,seal)==Result::Ok);check(State::SealAt(cls,6,seal).buff==27210+seal);auto b=s.Save();State restored;check(restored.Load(b.data(),b.size()));check(restored.Get(6).seal==seal);check(s.Power(cls,46)==30+25+seal*5);}}
printf("PASS %d zhenmo target/elite/boss, integer damage, star trigger/CD and seven-class seal selection/save checks; GUI pending.\n",n);}
