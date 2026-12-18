#pragma once
#include <algorithm>
#include <climits>
#include "char_def.h"
namespace cqyh { namespace physical_cadence {
// A replacement consumes the normal swing's turn. Explicit active skills and
// their authored sub-hits are not blanket-throttled as ordinary attacks.
inline int Base(int cls,int id) {
    if(cls==clsWarrior&&(id==1030||(id>=1430&&id<=1437)||id==1450||id==1451))return 1030;
    if(cls==clsMage&&id==2530)return 2530;
    if(cls==clsRogue&&id==1530)return 1530;
    if(cls==clsArcher&&(id==2040||id==2041))return id;
    if(cls==clsTaoist&&id==3000)return 3000;
    if(cls==clsSpear&&(id==1200||(id>=1600&&id<=1604)||id==1607))return 1200;
    if(cls==clsSorcerer&&id==3200)return 3200;
    return 0;
}
inline int Frames(int prepare,int hard,int extra,int fps,int reductionMs,bool reduceHard) {
    long long h=hard;
    if(reduceHard)h=(h*1000/fps-reductionMs)*fps/1000;
    h+=extra;
    return int((std::min)(static_cast<long long>(INT_MAX),
        (std::max)(1LL,static_cast<long long>(prepare)+(std::max)(0LL,h))));
}
struct Clock {
    const void* owner=nullptr;long long until=0;
    int Remaining(const void* who,long long now)const {
        return owner==who?int((std::min)(static_cast<long long>(INT_MAX),(std::max)(0LL,until-now))):0;
    }
    void Accept(const void* who,long long now,int frames){owner=who;until=now+(std::max)(1,frames);}
};
}}
