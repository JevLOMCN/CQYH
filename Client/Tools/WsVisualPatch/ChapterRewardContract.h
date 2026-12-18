#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include "ChapterRewardManifest.h"
namespace ws::chapter {
inline constexpr std::size_t NativeSize=0x1d0, ShadowSize=0x1f0;
inline constexpr std::array<std::uintptr_t,3> Consumers={0xc28c62,0xf144ba,0xf18464};
inline constexpr std::array<std::uintptr_t,3> Bounds={0xc28ccc,0xf149a9,0xf187dd};
inline bool IsConsumer(std::uintptr_t caller){for(auto p:Consumers)if(p==caller)return true;return false;}
inline bool Shadow(const void* source,std::size_t size,int profession,std::uintptr_t caller,int force,std::array<unsigned char,ShadowSize>& out){
    if(!source||size<NativeSize||profession!=6||!IsConsumer(caller)||force<0||force>=64)return false;
    std::int32_t actualForce{};std::memcpy(&actualForce,static_cast<const unsigned char*>(source)+4,4);
    if(actualForce!=force)return false;
    // This is a consumer-local view, NOT a seven-row native object. The old
    // IDs/Counts arrays overlap when indexing7th. Only class6 consumers see
    // this view: slot6 IDs at110, counts at1D0. Classes0..5 keep original ptr.
    std::memcpy(out.data(),source,NativeSize);
    std::memcpy(out.data()+0x110,kSorcererRewards[force].ids.data(),32);
    std::memcpy(out.data()+0x1d0,kSorcererRewards[force].counts.data(),32);
    return true;
}
}
