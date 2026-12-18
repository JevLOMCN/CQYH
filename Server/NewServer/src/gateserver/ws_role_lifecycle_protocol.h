#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
Result DecodeRoleLifecycleInbound(std::span<const std::uint8_t> packet);
Result EncodeRoleLifecycleOutbound(std::span<const std::uint8_t> packet);
}
