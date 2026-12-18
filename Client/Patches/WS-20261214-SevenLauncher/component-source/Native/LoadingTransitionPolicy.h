#pragma once
#include <cstdint>

// Heuristic presentation handoff, NOT an assertion that UE has finished loading.
// Keep the loading label until the same viewport responds and process reads stay
// unchanged for 1500ms. The caller owns the separate 60-second escape bound.
namespace loading_transition {
struct Policy {
    static constexpr std::uint64_t kStableMs=1500;
    std::uint64_t window=0,lastRead=0,stableSince=0;
    bool tracking=false;
    bool Observe(std::uint64_t now,std::uint64_t nextWindow,bool responsive,bool ioValid,std::uint64_t readBytes) {
        if(!nextWindow||!responsive||!ioValid){tracking=false;window=nextWindow;lastRead=readBytes;return false;}
        if(!tracking||window!=nextWindow||lastRead!=readBytes){
            tracking=true;window=nextWindow;lastRead=readBytes;stableSince=now;return false;
        }
        return now>=stableSince&&now-stableSince>=kStableMs;
    }
};
}
