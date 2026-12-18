#include "OwnedAssistFeature.h"
#include <cstdio>
#include <stdexcept>
int main(){int checks=0;for(unsigned op:{12u,14u,39u,1004u})for(unsigned size:{0u,139u,175u,176u,177u})for(unsigned mode=0;mode<8;++mode)for(bool thread:{false,true}){++checks;bool expected=op==12&&size==176&&mode==2&&thread;if(owned_assist_feature::Eligible(op,size,mode,thread)!=expected)throw std::runtime_error("untrusted feature boundary");}printf("PASS %d signed-begin caller policy boundaries; no game process used\n",checks);}