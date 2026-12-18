#pragma once
#include <cstdint>

namespace cqyh { namespace archer_double_shot {
constexpr std::uint32_t DelayMilliseconds=50;
// Native world actions run at16FPS. Round up, never schedule a second arrow
// in the same frame or call game objects from a background timer thread.
constexpr std::uint32_t DelayFrames=(DelayMilliseconds*16+999)/1000;
constexpr bool IsSecondArrow(int parent,int child)
{return parent==2041 && child>=20430 && child<=20433;}
constexpr bool Ready(std::uint32_t now,std::uint32_t due)
{return static_cast<std::int32_t>(now-due)>=0;}
}}
