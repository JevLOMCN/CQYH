#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
namespace cqyh { namespace mount {
// Reconstructed balance, explicitly approved by the user. Rates use 10000=100%.
struct Defaults {
    int xuanHoly=10, xuanDurationMs=15000, xuanCooldownMs=120000;
    int tigerPenetration=2000, tigerDurationMs=15000, tigerCooldownMs=120000;
    int tigerCleanseCooldownMs=60000, waveDodge=500, waveAgility=5;
    bool Set(const std::string& key,int value) {
        if(key=="xuan_holy"&&value>=0&&value<=10000)xuanHoly=value;
        else if(key=="xuan_duration_ms"&&value>=1000&&value<=3600000)xuanDurationMs=value;
        else if(key=="xuan_cooldown_ms"&&value>=1000&&value<=86400000)xuanCooldownMs=value;
        else if(key=="tiger_penetration"&&value>=0&&value<=10000)tigerPenetration=value;
        else if(key=="tiger_duration_ms"&&value>=1000&&value<=3600000)tigerDurationMs=value;
        else if(key=="tiger_cooldown_ms"&&value>=1000&&value<=86400000)tigerCooldownMs=value;
        else if(key=="tiger_cleanse_cooldown_ms"&&value>=1000&&value<=86400000)tigerCleanseCooldownMs=value;
        else if(key=="wave_magic_dodge"&&value>=0&&value<=10000)waveDodge=value;
        else if(key=="wave_agility"&&value>=0&&value<=10000)waveAgility=value;
        else return false;
        return true;
    }
};
inline std::int64_t Penetrated(std::int64_t defense,int rate) {
    return (std::max)(std::int64_t(0),defense)*(10000-std::clamp(rate,0,10000))/10000;
}
} }
