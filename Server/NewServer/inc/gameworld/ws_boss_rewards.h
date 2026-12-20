#pragma once
#include <string>
#include <vector>
#include <utility>
#include "ws_privilege_price_policy.h"

namespace cqyh::boss_rewards {
inline constexpr int BagValue(int id) {
    constexpr int values[]={1,2,3,5,10,50,100,500,1000};
    return id>=1510107 && id<=1510115 ? values[id-1510107] : 0;
}
inline constexpr int BagCredit(int id) {
    return BagValue(id)*privilege_price::WalletUnitsPerYuanbao;
}
inline constexpr bool RandomCut(int id,int scene) {
    // Huangquan and Bull King are explicit exceptions. Scene IDs are not chronological.
    if(id==5273 || id==5657 || id==5283 || id==5148) return true;
    return (scene>=231 && scene<=245) || (scene>=105 && scene<=126) ||
           (scene>=128 && scene<=139) || scene==141 || scene==230 ||
           (scene>=247 && scene<=249);
}
inline const char* U(const char8_t* s){return reinterpret_cast<const char*>(s);}
inline std::string Welcome(const char* name) {
    return std::string(U(u8"欢迎【"))+name+U(u8"】来到传奇世界");
}
inline std::string Kill(const char8_t* boss,const char* player) {
    return std::string(U(u8"【世界首领】"))+U(boss)+U(u8" 已被【")+player+U(u8"】击杀！");
}
struct Drops {
    std::vector<std::pair<std::string,long long>> entries;
    void add(const char* name,int count) {
        if(!name||!*name||count<=0)return;
        for(auto& entry:entries)if(entry.first==name){entry.second+=count;return;}
        entries.emplace_back(name,count);
    }
    template<class Send>
    void report(const char8_t* boss, Send send) const {
        const auto prefix=std::string(U(u8"【系统】"))+U(boss)+U(u8"掉落了 ");
        std::string line=prefix;
        for(const auto& entry:entries) {
            auto part=entry.first;
            if(entry.second>1)part+=U(u8"×")+std::to_string(entry.second);
            if(line!=prefix && line.size()+3+part.size()>240){send(line);line=prefix;}
            if(line!=prefix)line+=U(u8"、");
            line+=part;
        }
        if(line!=prefix)send(line);
    }
};
}
