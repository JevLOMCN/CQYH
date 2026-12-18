#pragma once
#include <cstdint>
namespace owned_return_identity {
inline bool Allowed(std::uint32_t current,std::uint32_t selected,std::uint32_t retired){
 return selected&&(!current||current==selected||(retired&&current==retired));
}
inline bool Permit(bool savedListCommitted,bool sameController,bool samePawn,
 std::uint64_t oldEpoch,std::uint64_t newEpoch,std::uint32_t retired,
 std::uint32_t current,std::uint32_t controller,std::uint32_t selected){
 return savedListCommitted&&sameController&&oldEpoch&&newEpoch>oldEpoch&&retired&&
  Allowed(current,selected,retired)&&Allowed(controller,selected,retired)&&
  (current!=retired||samePawn);
}
}
