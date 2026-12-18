#pragma once
#include <cstddef>
#include <cstdint>
namespace cqyh { namespace client_services {
// Deliberately disabled, including stale answer/time-out entry points.
inline constexpr bool OnlineQuizEnabled=false;
inline bool ExpansionCost(int current,int count,int initial,int maximum,const int* costs,int& total){
 if(!costs||count<=0||current<initial||current>maximum||count>maximum-current)return false;
 std::int64_t sum=0;
 for(int i=0;i<count;++i){int cost=costs[current-initial+i];if(cost<0)return false;sum+=cost;if(sum>2147483647)return false;}
 total=int(sum);return true;
}

template<std::size_t ConfiguredSlots>
inline bool WarehouseExpansionCost(int current, int count, int initial, int maximum,
                                   const int (&firstPageCosts)[ConfiguredSlots], int& total)
{
    if (count <= 0 || current < initial || current > maximum || count > maximum - current)
        return false;
    constexpr int pageSize = 72;
    std::int64_t sum = 0;
    for (int slot = current + 1; slot <= current + count; ++slot)
    {
        const auto index = static_cast<std::size_t>(slot - initial - 1);
        // Preserve the configured first-page prices. Pages two and three use
        // the matching three-page game's per-slot gold prices.
        const int cost = index < ConfiguredSlots ? firstPageCosts[index]
            : slot <= 2 * pageSize ? 400000 : 500000;
        if (cost < 0)
            return false;
        sum += cost;
        if (sum > 2147483647)
            return false;
    }
    total = static_cast<int>(sum);
    return true;
}
}}
