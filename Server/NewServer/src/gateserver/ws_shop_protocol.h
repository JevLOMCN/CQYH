#pragma once
#include "ws_protocol.h"

namespace cqyh::ws {
struct ShopSettings {
    // Resolve from the authoritative native item template: BOP(3) or BINDED(10)
    // becomes bound on purchase. Unknown templates fail closed; never infer from currency.
    std::function<std::optional<bool>(std::uint32_t)> boundOnPurchase;
};
// Reuses native shop/role/item-bag business. Does not fabricate transaction ACKs.
Result DecodeShopInbound(std::span<const std::uint8_t> wire);
Result EncodeShopOutbound(std::span<const std::uint8_t> nativePacket, const ShopSettings& settings);
}
