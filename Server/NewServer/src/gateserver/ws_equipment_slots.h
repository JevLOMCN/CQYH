#pragma once
#include <cstdint>
namespace cqyh::ws {
// WS reference equipment15 is the native automatic-recovery container0.
inline void EquipmentSlotToNative(std::uint8_t& container, std::uint8_t& slot) {
    if(container==0 && slot==15){container=6;slot=0;}
}
inline void EquipmentSlotToWs(std::uint8_t& container, std::uint8_t& slot) {
    if(container==6 && slot==0){container=0;slot=15;}
}
}
