#pragma once
#include "ws_protocol.h"

namespace cqyh::ws {
// Leaf wire adapters only. Native MS owns the live line catalogue and congestion
// calculation; native GS/JumpTo owns all role-state/target-line authorization.
// Unsupported IDs are never treated as a guessed route request.
Result DecodeRouteInbound(std::span<const std::uint8_t> wire);
Result EncodeRouteOutbound(std::span<const std::uint8_t> nativePacket);
}
