#pragma once
namespace cqyh { namespace sorcerer {
constexpr int DevourAmount(int maximum, int rate, int fixed = 0)
{
    if (maximum <= 0 || rate < 0 || fixed < 0) return 0;
    const long long result = static_cast<long long>(maximum) * rate / 10000 + fixed;
    return result > 0x7fffffff ? 0x7fffffff : static_cast<int>(result);
}
constexpr bool CanPayDevour(int currentMp, int cost, bool dead)
{
    return !dead && cost > 0 && currentMp >= cost;
}
}}
