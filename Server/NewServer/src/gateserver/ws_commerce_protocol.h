#pragma once
#include "ws_protocol.h"
namespace cqyh::ws {
struct CommerceSettings {
 std::function<Result(std::span<const std::uint8_t>,std::size_t&)> encodeItemRecord;
};
Result DecodeCommerceInbound(std::span<const std::uint8_t> packet);
Result EncodeCommerceOutbound(std::span<const std::uint8_t> packet,const CommerceSettings& settings);
}
