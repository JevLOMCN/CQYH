#include "AutoSkillPriorityPolicy.h"
#include <cassert>
#include <limits>
#include <iostream>
int main(){
    using namespace ws::visual;unsigned checked=0;
    for(unsigned bits=0;bits<512;++bits){
        AutoPriorityState s{bool(bits&1),bool(bits&2),bool(bits&4),bool(bits&8),bool(bits&16),int(bool(bits&32)),int(bool(bits&64)),int(bool(bits&128)),bool(bits&256)};
        const bool expected=s.readable&&s.mainController&&!s.mounted&&!s.nested&&s.replaceFront&&!s.actionCount&&!s.cannotInterrupt&&!s.totalCommands&&s.nativeCanUse;
        assert(EvaluateAutoBeforeManual(s)==expected);++checked;
    }
    assert(DueNativePractice({123,true,0},{456,true,-1})==123);
    assert(DueNativePractice({123,true,1},{456,true,-1})==456);
    assert(DueNativePractice({123,false,-1},{456,false,-1})==0);
    assert(DueNativePractice({123,true,std::numeric_limits<float>::quiet_NaN()},{456,true,0})==456);
    assert(ObserveAutoAdmission(0,1,false)==AutoAdmission::QueueAdded);
    assert(ObserveAutoAdmission(0,0,true)==AutoAdmission::DesireOnly);
    assert(ObserveAutoAdmission(0,0,false)==AutoAdmission::None);
    assert(ObserveAutoAdmission(-1,1,true)==AutoAdmission::None);
    std::cout<<checked<<" priority guard combinations plus practice order, NaN, queue/intent distinction and manual preservation passed\n";
}
