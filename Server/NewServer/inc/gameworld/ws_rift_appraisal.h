#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace cqyh::rift {
inline constexpr int Lobby=40;
inline constexpr int Appraiser=6571;
inline constexpr int Entrance=6572;
inline constexpr int AppraisalQuest=10000282;
inline constexpr int AppraisalProgress=1156;
inline constexpr int OptionBase=901400;
inline constexpr int Backpack=1;
inline constexpr int SlotLimit=72;

struct Recipe {
    int input;
    int output;
    int level;
};

inline constexpr std::array Recipes{
    Recipe{119010,2004008,35},
    Recipe{119000,2004001,40},
    Recipe{119001,2004002,45},
    Recipe{119002,2004003,50},
    Recipe{119003,2004004,55},
    Recipe{119004,2004005,60},
    Recipe{119008,2004006,65},
    Recipe{119009,2004007,70},
    Recipe{119011,2004008,35},
    Recipe{119005,2004001,40},
    Recipe{119006,2004004,55},
    Recipe{119007,2004005,60},
};

inline constexpr const Recipe* AppraisalRecipe(int item)
{
    for (const auto& recipe:Recipes)
        if (recipe.input==item) return &recipe;
    return nullptr;
}

// WS 263 submits the selected container and slot, never an item or a result.
// Only an ordinary backpack slot can address the native appraiser.
inline constexpr int DecodeAppraisal(std::span<const std::uint8_t> packet)
{
    if (packet.size()!=4 || packet[0]!=7 || packet[1]!=1 || packet[2]!=Backpack ||
        packet[3]>=SlotLimit) return 0;
    return OptionBase+packet[3];
}

inline constexpr bool IsAppraisal(int option)
{
    return option>=OptionBase && option<OptionBase+SlotLimit;
}
}
