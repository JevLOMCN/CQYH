#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <span>
namespace ws::visual {
// Actual Shipping GetMPMaterial: class<6 selects the MP material; otherwise
// it falls back to Blood_Half. Extend only the class6 presentation boundary.
inline constexpr std::uint32_t kMpClassCheckRva=0x105ac3d;
inline constexpr std::array<std::uint8_t,16> kMpClassCheck{
    0x80,0xb9,0x8b,0,0,0,6,0x73,9,0x48,0x8b,0x83,0x94,4,0,0};
inline bool BuildMpClassCheck(std::span<const std::uint8_t> original,std::array<std::uint8_t,16>& result){
    if(original.size()!=kMpClassCheck.size()||!std::equal(original.begin(),original.end(),kMpClassCheck.begin()))return false;
    result=kMpClassCheck;result[6]=7;return true;
}
}
