#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
inline constexpr std::uint16_t NativeTalentMessage=510;
Result DecodeTalentInbound(std::span<const std::uint8_t> packet);
Result EncodeTalentOutbound(std::span<const std::uint8_t> packet);
}
