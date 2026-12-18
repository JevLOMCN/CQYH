#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
Result DecodeRoleDetailInbound(std::span<const std::uint8_t>);
Result EncodeRoleDetailOutbound(std::span<const std::uint8_t>);
}
