#include "sorcerer_login_policy.h"
#include <cassert>
#include <iostream>
using cqyh::ws::SorcererLoginPolicy;
int main(){
 for(int c=-1;c<9;++c)if(c!=6)for(int s:{0,1030,3200,3201})for(bool learned:{false,true})for(bool locked:{false,true}){auto p=SorcererLoginPolicy(c,learned,s,locked);assert(!p.learnNormal&&!p.unlockNormal&&!p.equipNormal);}
 auto p=SorcererLoginPolicy(6,false,0,true);assert(p.learnNormal&&p.unlockNormal&&p.equipNormal);
 p=SorcererLoginPolicy(6,true,3200,false);assert(!p.learnNormal&&!p.unlockNormal&&!p.equipNormal);
 p=SorcererLoginPolicy(6,true,3200,true);assert(!p.learnNormal&&p.unlockNormal&&!p.equipNormal);
 for(int s:{1030,3201,3217,4321}){p=SorcererLoginPolicy(6,true,s,true);assert(!p.learnNormal&&!p.unlockNormal&&!p.equipNormal);}
 p=SorcererLoginPolicy(6,false,3201,false);assert(p.learnNormal&&!p.unlockNormal&&!p.equipNormal);
 std::cout<<"Sorcerer-only/idempotent/nonempty-slot-preservation checks passed\n";
}
