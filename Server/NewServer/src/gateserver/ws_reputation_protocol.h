#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
Result DecodeReputationInbound(std::span<const std::uint8_t> packet);
Result EncodeReputationOutbound(std::span<const std::uint8_t> nativePacket);
}
