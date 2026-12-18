#include "AutoSkillMountPolicy.h"
#include <cassert>
using namespace ws::visual;
int main()
{
    constexpr AutoSkillSource automatic[]={AutoSkillSource::Buff,AutoSkillSource::Practice,
        AutoSkillSource::DelayedPracticeClear};
    for(auto source:automatic){
        assert(SuppressAutomaticSkill(source,{true,true,0,0}));
        assert(SuppressAutomaticSkill(source,{true,false,1,0}));
        assert(SuppressAutomaticSkill(source,{true,false,0,1}));
        assert(SuppressAutomaticSkill(source,{false,false,0,0}));
        assert(!SuppressAutomaticSkill(source,{true,false,0,0}));
        assert(SuppressAutomaticSkill(source,{true,false,0,0,true}));
    }
    assert(!SuppressAutomaticSkill(AutoSkillSource::Manual,{true,true,1,1}));
    assert(!SuppressAutomaticSkill(AutoSkillSource::Unknown,{false,true,1,1}));
    assert(AutoSkillCaller(0x11bbe95)==AutoSkillSource::Buff);
    assert(AutoSkillCaller(0x11c739f)==AutoSkillSource::Practice);
    assert(AutoSkillCaller(0x11c7375)==AutoSkillSource::DelayedPracticeClear);
    assert(AutoSkillCaller(0x11abc8d)==AutoSkillSource::Unknown);
}
