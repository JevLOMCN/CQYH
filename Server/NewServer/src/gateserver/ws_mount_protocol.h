#pragma once
#include "ws_protocol.h"
#include <array>
namespace cqyh::ws {
// Owned by one connection; clear on role selection/logout, never share across users.
inline constexpr std::uint16_t CurrentMountProfileRequest = 909;
struct MountState {
    std::vector<std::uint8_t> owned;
    std::array<std::uint8_t,8> souls{};
    bool haveList = false;
    bool sixSoulSlots = false;
    std::uint32_t role = 0;
};
Result EncodeMountOutbound(std::span<const std::uint8_t> nativePacket, MountState& state);
Result DecodeMountInbound(std::span<const std::uint8_t> wirePacket);
}
