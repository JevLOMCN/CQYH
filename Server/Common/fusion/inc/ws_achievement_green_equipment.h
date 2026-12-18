#pragma once

#include <span>

namespace cqyh::achievement {

// EquipDress uses the pipe-separated item IDs in Green's ConditionDesc0.
// Keep the exact eligible templates, including the newer profession variants.
inline constexpr int CityWeapons[] = {
    99900045, 99900048, 99900049, 99900050, 99900060, 99900062, 99900063, 99900064,
    99900080, 99900082, 99900109, 99900111, 99900209, 99900211
};
inline constexpr int CityCloaks[] = {
    59900101, 59900102, 59900103, 59900104, 59900105, 59900106, 59900107, 59900108, 59900109, 59900110
};
inline constexpr int CityArmor[] = {
    59900001, 59900002, 59900003, 59900004, 59900005, 59900006, 59900007, 59900008,
    59900009, 59900010, 59900011, 59900012, 59900013, 59900014, 59900015, 59900016,
    59900017, 59900018, 59900019, 59900020, 59900021, 59900022, 59900023, 59900024,
    59900025, 59900026, 59900027, 59900028
};
inline constexpr int LegendHelmets[] = {
    99999001, 99999002, 99999003, 99999004, 99999025, 99999031, 99999037
};
inline constexpr int LegendBoots[] = {
    99999005, 99999006, 99999007, 99999008, 99999026, 99999032, 99999038
};
inline constexpr int LegendBelts[] = {
    99999009, 99999010, 99999011, 99999012, 99999027, 99999033, 99999039
};

constexpr std::span<const int> GreenEquipmentTemplates(int achievement)
{
    switch (achievement)
    {
    case 233: return CityWeapons;
    case 234: return CityCloaks;
    case 235: return CityArmor;
    case 236: return LegendHelmets;
    case 237: return LegendBoots;
    case 238: return LegendBelts;
    default: return {};
    }
}

}
