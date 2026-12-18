#pragma once
#include <algorithm>
#include <iterator>
namespace cqyh { namespace f12 {
// Actual current client AssistItem_classic potion/return-scroll IDs, no rewards.
inline bool AllowedProtectionItem(unsigned item){
 static constexpr unsigned items[]={301,302,303,306,307,308,321,322,323,326,327,328,331,351,352,353,356,357,358,361,362,363,366,367,368,371,372,373,376,377,378,381,382,383,386,387,388,391,392,393,394,395,396,397,398,399,400,401,402,403,404,405,406,407,408,409,410,411,412,413,416,417,418,420,610,611,612,613,614,615,616,617,618,619,620,621,622,623,624,625,80001,80005,80007,80101,80105,80107,80201,80202,80203,80206};
 return std::binary_search(std::begin(items),std::end(items),item);
}
inline bool AllowedBasicPotion(unsigned item){
 static constexpr unsigned items[]={301,302,303,306,307,308,321,322,323,326,327,328,331,351,352,353,356,357,358,361,362,363,366,367,368,371,372,373,376,377,378,381,382,383,386,387,388,391,392,393,394,395,396,397,398,399,400,401,402,403,404,405,406,407,408,409,410,411,412,413,416,417,418,420,610,611,612,613,614,615,616,617,618,619,620,621,622,623,624,625};
 return std::binary_search(std::begin(items),std::end(items),item);
}
// Bound/unbound: sun, strong sun, healing medicine. Automatic use only;
// manual item cooldowns remain the existing native rules.
inline bool InstantProtectionItem(unsigned item){return item==351||item==352||item==353||item==356||item==357||item==358;}
}}
