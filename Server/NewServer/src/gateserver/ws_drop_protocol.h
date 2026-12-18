#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
struct DropSettings {
    std::function<Result(std::span<const std::uint8_t>,std::size_t&)> encodeItemRecord;
};
Result EncodeDropOutbound(std::span<const std::uint8_t> nativePacket,const DropSettings& settings);
Result DecodeDropInbound(std::span<const std::uint8_t> wirePacket);
}
