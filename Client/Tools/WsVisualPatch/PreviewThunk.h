#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
namespace ws::visual {
// The verified original function reaches its WA-default LEA after five DEC EDX
// operations. Only original class6 therefore has EDX==1 at this exact site.
inline bool BuildPrefixThunk(std::array<std::uint8_t,34>& code,std::uintptr_t address,
    std::uintptr_t nextInstruction,std::uintptr_t warrior,std::uintptr_t sorcerer) {
    const auto displacement=static_cast<std::int64_t>(nextInstruction)-static_cast<std::int64_t>(address+34);
    if(displacement<std::numeric_limits<std::int32_t>::min()||displacement>std::numeric_limits<std::int32_t>::max())return false;
    code={0x9c,0x83,0xfa,0x01,0x75,0x0c,0x49,0xb8,0,0,0,0,0,0,0,0,
          0xeb,0x0a,0x49,0xb8,0,0,0,0,0,0,0,0,0x9d,0xe9,0,0,0,0};
    std::memcpy(code.data()+8,&sorcerer,8);std::memcpy(code.data()+20,&warrior,8);
    const auto rel=static_cast<std::int32_t>(displacement);std::memcpy(code.data()+30,&rel,4);
    return true;
}
}
