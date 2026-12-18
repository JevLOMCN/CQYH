#pragma once
#include <map>
class CRole;
namespace cqyh::mine {
struct Route { int from,link,to,reverse,x,y,z; };
// Walkable interior cells, in cm. The two sides both use client link 3.
inline constexpr Route routes[]={{123,6,131,4,121280,26688,8208},
    {131,4,123,6,126144,26048,8976},{131,5,133,2,127808,14400,19872},
    {133,2,131,5,143296,40256,8208}};
inline const Route* Find(int from,int link,int to){
    for(const auto& r:routes)if(r.from==from&&r.link==link&&r.to==to)return &r;
    return nullptr;
}
struct Arrival {
    int map,reverse,x,y,frames=0;
    bool Keep(int scene,int px,int py,int fps){
        if(scene!=map)return false;
        // Allow intentional return after walking away from the landing cell.
        const long long dx=(static_cast<long long>(px)-x)/1024,dy=(static_cast<long long>(py)-y)/1024;
        return ++frames<=fps*3 && dx*dx+dy*dy<400*400;
    }
    bool Blocks(int scene,int link) const{return scene==map&&link==reverse;}
};
inline std::map<CRole*,Arrival> arrivals;
}
