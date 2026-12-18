#pragma once
#include <set>
#include <cstdint>
namespace cqyh::team_pve {
// Existing Green 73/medium1 is eleven authored, non-respawning monsters.
// Only deaths from the admitted private copy may satisfy this objective.
struct Objective {
    static constexpr unsigned Target=11;
    std::set<std::uint32_t> deaths;
    bool Record(std::uint32_t id,int map,int medium,bool hosted,bool summon,bool dead) {
        if(map!=73||medium!=1||hosted||summon||!dead||!id||deaths.size()>=Target)return false;
        return deaths.insert(id).second&&deaths.size()==Target;
    }
};
inline constexpr int DaySlot=2046,ScoreSlot=2047;
inline constexpr int Map=73,JoinVar=887,CompleteVar=433,ClaimVar=888,Milestone=1079;
inline constexpr int Experience=800000,Silver=13000;
inline constexpr int Choices[3]{2411,2421,2431};
}
