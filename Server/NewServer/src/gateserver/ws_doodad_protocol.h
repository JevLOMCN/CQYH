#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
// WS Shipping uses the native 17-byte doodad record, with different message IDs.
Result EncodeDoodadOutbound(std::span<const std::uint8_t> nativePacket);
Result DecodeDoodadInbound(std::span<const std::uint8_t> wirePacket);
}
