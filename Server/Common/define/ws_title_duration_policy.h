#pragma once
#include <cstdint>
namespace cqyh { namespace title_duration {
// Native stores/sends remaining seconds. The WS title UI uses minutes.
constexpr std::uint32_t Minutes(std::uint32_t seconds){return seconds==0xffffffffu?seconds:seconds/60u;}
}}
