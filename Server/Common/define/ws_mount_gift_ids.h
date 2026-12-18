#pragma once
#include <array>
namespace cqyh::mount_gift {
inline constexpr std::array<int,5> Items={19990001,19990002,19990003,19990004,19990005};
inline constexpr std::array<int,5> PreviousItems={1502103,1502104,1502105,1502106,1502107};
inline constexpr int Tier(int id){for(int i=0;i<5;i++)if(Items[i]==id)return i;return -1;}
inline constexpr int BuyVariable(int id){int tier=Tier(id);return tier<0?0:241+tier;}
inline constexpr int PreviousItem(int id){int tier=Tier(id);return tier<0?0:PreviousItems[tier];}
}
