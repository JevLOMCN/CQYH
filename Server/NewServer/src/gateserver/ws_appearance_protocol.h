#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
// Explicit native profile constants from Common/fusion/inc/wings_data.h (no Lua/data-manager dependency).
inline constexpr std::uint16_t kNativeWingIdBase=39501;
inline constexpr unsigned kNativeWingIdBits=31;
// Required caller-owned gameplay setting. Neither possession nor level implies enabled.
struct AppearanceSettings { bool wingSystemEnabled; };
// Native wing snapshot -> WS27. Does not handle plugin RPC or mutate role state.
Result EncodeAppearanceOutbound(std::span<const std::uint8_t> nativePacket,const AppearanceSettings& settings);
// Owned current-client request906 / native511-carried response907. These are
// separate from legacy WS27 and never infer ownership from a client request.
Result DecodeAppearanceInbound(std::span<const std::uint8_t> wire);
Result EncodeAppearanceCarrier(std::span<const std::uint8_t> nativePacket);
}
