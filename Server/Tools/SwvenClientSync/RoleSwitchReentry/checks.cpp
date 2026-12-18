#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include "OwnedReturnIdentityPolicy.h"
int main(){unsigned n=0;auto check=[&](bool value){++n;if(!value){printf("FAIL %u\n",n);exit(1);}};
 using namespace owned_return_identity;
 for(unsigned selected:{100u,101u})for(unsigned current:{0u,100u,101u,102u})for(unsigned ctrl:{0u,100u,101u,102u}){
  const bool expected=(current==0||current==selected||current==100)&&(ctrl==0||ctrl==selected||ctrl==100);
  check(Permit(true,true,true,1,2,100,current,ctrl,selected)==expected);
  check(!Permit(false,true,true,1,2,100,current,ctrl,selected));
  check(!Permit(true,false,true,1,2,100,current,ctrl,selected));
  check(!Permit(true,true,true,2,2,100,current,ctrl,selected));
  check(!Permit(true,true,true,3,2,100,current,ctrl,selected));
  check(!Permit(true,true,true,0,2,100,current,ctrl,selected));
 }
 check(!Permit(true,true,false,1,2,100,100,100,101));
 check(Permit(true,true,false,1,2,100,0,100,101));
 check(!Permit(true,true,true,1,2,0,0,0,101));
 check(!Permit(true,true,true,1,2,100,0,0,0));
 printf("PASS %u saved-return identity boundary cases; no client or player mutations.\n",n);
}
