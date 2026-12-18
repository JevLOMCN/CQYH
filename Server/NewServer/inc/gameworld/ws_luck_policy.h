#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace cqyh::luck {
inline constexpr int MinimumLevel=10, MaximumValue=10000;
inline constexpr int ValueVariable=1987, ClosedVariable=1988, LastClaimVariable=1989;
inline constexpr int ClaimCountVariable=664;
inline constexpr int ClaimOption=900081, ToggleOption=900082;
inline constexpr int HudCloseOption=900084, HudOpenOption=900085;
inline constexpr std::uint16_t ValuePacket=387, EnabledPacket=389, OwnerPacket=437;

// Client scene.txt LuckyValueEnable, with all 117 enabled rows checked against
// the installed server scene ID and ExportMapName.
inline constexpr std::array Scenes{
    50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,87,93,102,104,105,106,
    108,109,111,112,113,114,115,116,117,118,123,124,125,126,131,135,136,137,138,
    139,141,146,148,149,155,156,157,158,159,160,161,162,163,164,167,168,169,170,
    171,172,173,180,187,188,189,190,191,193,194,195,196,197,198,201,202,203,204,
    205,206,208,209,210,211,212,213,214,215,216,219,220,221,222,223,224,225,226,
    229,230,231,232,233,234,235,236,237,238,239,240,241,242,243,244,245,248
};

constexpr bool EnabledScene(int scene)
{
    return std::binary_search(Scenes.begin(), Scenes.end(), scene);
}

constexpr int DailyValue(unsigned activePrivilege)
{
    // Internal type 7 is the existing server's canonical Supreme tier.
    switch (activePrivilege)
    {
    case 6: case 7: case 9: return 1200;
    case 4: case 8: return 700;
    case 2: return 400;
    default: return 100;
    }
}

constexpr int Value(int saved)
{
    return (std::clamp)(saved, 0, MaximumValue);
}

constexpr bool IsActive(int level, int value, bool closed)
{
    return level >= MinimumLevel && Value(value) > 0 && !closed;
}

constexpr bool ClaimedToday(int saved, std::uint32_t now, int timezone)
{
    return saved > 0 && (std::int64_t(saved) + timezone) / 86400 >= (std::int64_t(now) + timezone) / 86400;
}
}
