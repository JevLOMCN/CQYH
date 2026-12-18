#include "sorcerer_cond_switch_math.h"
#include <cassert>
#include <algorithm>
using namespace cqyh::sorcerer;
int main()
{
    static_assert(DevourAmount(2300,1000)==230);
    static_assert(DevourAmount(10000,1300)==1300);
    static_assert(DevourAmount(10000,1600)==1600);
    static_assert(DevourAmount(10000,2000)==2000);
    static_assert(DevourAmount(0,1000)==0);
    static_assert(DevourAmount(0x7fffffff,10000,5)==0x7fffffff);
    assert(!CanPayDevour(99,100,false));
    assert(!CanPayDevour(100,100,true));
    assert(!CanPayDevour(100,0,false));
    // Five paid ticks; insufficient MP must leave HP unchanged and stop.
    int mp=450,hp=10,ticks=0;
    for(int i=0;i<5;++i) {
        int cost=DevourAmount(1000,1000);
        if(!CanPayDevour(mp,cost,false)) break;
        mp-=cost;hp=std::min(1000,hp+DevourAmount(1000,2000));++ticks;
    }
    assert(ticks==4&&mp==50&&hp==810);
    // Signed conversion is reversible. This does not establish originalX5
    // units: applying these values to native base8/12 was invalid and withdrawn.
    for(int milliseconds:{-810,-1110,-1310,-1610}) {
        int frames=milliseconds*16/1000;
        assert(frames<0);
        assert(frames+(-milliseconds)*16/1000==0);
    }
}
