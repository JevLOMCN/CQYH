#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
// Configured wallet IDs0..19 retain their native balances and limits.
// Persistent extras live in the validated v3 item-block wallet extension.
Result EncodeMoneyOutbound(std::span<const std::uint8_t> nativePacket);
}
