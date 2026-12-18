#pragma once
#include <array>
namespace cqyh::rift {
inline constexpr int PendingLevel=2044,PendingDay=2045;
inline constexpr int EnterBase=901500,ClaimOption=901600,LeaveOption=901601;
struct BasicRoute { int level,map,stone,progress,material,count; };
inline constexpr std::array BasicRoutes{
    BasicRoute{35,41,2004008,1157,140001,4},
    BasicRoute{40,42,2004001,1158,140001,6},
    BasicRoute{45,44,2004002,0,140002,1},
    BasicRoute{50,43,2004003,1159,140002,4},
    BasicRoute{55,45,2004004,0,140002,6},
    BasicRoute{60,46,2004005,0,140002,8},
    BasicRoute{65,47,2004006,0,140002,11},
    BasicRoute{70,47,2004007,0,140002,14},
};
inline constexpr const BasicRoute* FindStone(int stone){for(const auto& r:BasicRoutes)if(r.stone==stone)return &r;return nullptr;}
inline constexpr const BasicRoute* FindLevel(int level){for(const auto& r:BasicRoutes)if(r.level==level)return &r;return nullptr;}
inline constexpr bool BasicMap(int map){return map>=41&&map<=47;}
}
