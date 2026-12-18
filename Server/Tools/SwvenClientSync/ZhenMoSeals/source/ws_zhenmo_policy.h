#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
namespace cqyh::talent::zhenmo {
// Native qualities1..7 are non-boss monsters, including elite6 and rare7.
inline bool Ordinary(bool npc,bool pet,bool profit,int quality){return npc&&!pet&&profit&&quality>=1&&quality<=7;}
inline bool Boss(bool npc,bool pet,int quality){return npc&&!pet&&quality==8;}
inline int OrdinaryMaximum(int level,bool sun){return (std::clamp)(level,0,30)+(sun?10:0);}
inline int BossDamage(std::int64_t damage,bool moon){damage=(std::clamp)(damage,std::int64_t(0),std::int64_t((std::numeric_limits<int>::max)()));return int((std::min)(moon?damage*110/100:damage,std::int64_t((std::numeric_limits<int>::max)())));}
inline bool TriggerStar(bool selected,bool eligible,bool alive,int damage,bool active,bool cooldown){return selected&&eligible&&alive&&damage>0&&!active&&!cooldown;}
inline constexpr int StarResistance=500,StarDurationMs=10000,StarCooldownMs=120000;
}
