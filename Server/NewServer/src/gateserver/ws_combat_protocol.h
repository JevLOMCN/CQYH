#pragma once
#include "ws_protocol.h"

namespace cqyh::ws {
// Native combat results only. Never manufactures a hit, damage or cast ACK.
Result EncodeCombatOutbound(std::span<const std::uint8_t> nativePacket);
// Mapping by named meanings in native SPELL_FLAG_BITS and WS 技能命中反馈.
// Legacy WS keeps normal at bit5 and critical at bit10. Current Shipping's
// critical bit0 is restored by the managed swven adapter, not this legacy Gate.
std::optional<std::uint16_t> CombatFlagsToWs(std::uint16_t nativeFlags);
}
