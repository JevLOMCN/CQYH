#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
inline constexpr std::uint16_t NativePrivilegeMessage=511;
Result DecodePrivilegeInbound(std::span<const std::uint8_t> packet);
Result EncodePrivilegeOutbound(std::span<const std::uint8_t> packet);
}
