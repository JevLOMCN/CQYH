#pragma once
#include "ws_protocol.h"

namespace cqyh::ws {
// Called only after the WS transport has removed XOR and framing.
// UI uploads may produce several native packets; forward each independently.
Result DecodeUiInbound(std::span<const std::uint8_t> wire);
Result EncodeUiOutbound(std::span<const std::uint8_t> nativePacket);
// Only the proven 12 active positions are bidirectional. WS has another 12
// positions which require server storage/business changes, not an ID rewrite.
std::optional<std::uint8_t> UiActiveSlotToNative(std::uint8_t wsSlot);
std::optional<std::uint8_t> UiActiveSlotToWs(std::uint8_t nativeSlot);
}
