#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
struct ChatSettings {
    // Required for player speech: the native chat packet does not carry level.
    // Do not substitute the receiving character's level for another speaker.
    std::function<std::optional<std::int32_t>(std::uint32_t)> roleLevel;
};
Result DecodeChatInbound(std::span<const std::uint8_t> wire);
Result EncodeChatOutbound(std::span<const std::uint8_t> nativePacket, const ChatSettings& settings);
}
