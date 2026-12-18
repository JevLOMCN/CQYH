#include "candidate/ws_talent_effect_policy.h"
#include <cassert>
#include <iostream>
using namespace cqyh::talent;
int main(){
 assert(MainAttackAttribute(0)==7&&MainAttackAttribute(5)==7);assert(MainAttackAttribute(1)==9&&MainAttackAttribute(6)==9);assert(MainAttackAttribute(2)==13&&MainAttackAttribute(3)==15&&MainAttackAttribute(4)==11);assert(!MainAttackAttribute(-1)&&!MainAttackAttribute(7));
 assert(RecoveryAmount(1000,100)==45);assert(RecoveryAmount(99,1)==0);assert(RecoveryAmount(1000,10)==4);assert(!RecoveryAmount(-1,100)&&!RecoveryAmount(100,-1));assert(RecoveryAmount(1000000,1000000)==450000000);
 assert(HolyComponent(99,100,1,false)==99);assert(HolyComponent(99,100,2,false)==24);assert(!HolyComponent(99,100,1,true));assert(!HolyComponent(101,100,1,false));
 assert(sizeof(Effects)/sizeof(Effects[0])==98);for(const auto& byClass:Definitions)for(const auto& slot:byClass)for(const auto& seal:slot.seals)assert(FindEffect(seal.buff));
 State s;auto pay=[](int,int){return true;};for(int slot=0;slot<6;++slot){s.Activate(2041+slot,60);while(s.Get(slot).level<30){while(s.Get(slot).experience<Costs[slot][s.Get(slot).level].experience)s.Inject(slot,60,0,pay);s.Upgrade(slot,60,pay);}s.Select(slot,60,1,0);}
 assert(ExtendedStats::Selected(s,1,60).values==ExtendedStats::Selected(s,6,60).values);assert((ExtendedStats::Selected(s,6,0).values==std::array<int,6>{}));
 assert(RecoveryAmount(2147483647,2147483647)==2147483647);
 assert(ResistanceAdjusted(1000,210)==979);assert(ResistanceAdjusted(1000,0)==1000);assert(ResistanceAdjusted(1000,10000)==0);assert(ResistanceAdjusted(1000,-1)==1000);assert(ResistanceAdjusted(2147483647,210)>0);
 std::cout<<"PASS talent effect policy: all98 direct effects resolved, distinct foreign attribute storage, seven-class attack source, recovery/holy arithmetic, sorcerer=mage selection\n";
}
