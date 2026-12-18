#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
// Authored Kismet role-variable events verified in the current WS cinematic maps.
bool IsWsCinematicRoleVariable(std::uint16_t index);
Result DecodeCinematicInbound(std::span<const std::uint8_t> packet);
Result EncodeCinematicOutbound(std::span<const std::uint8_t> packet);
}
