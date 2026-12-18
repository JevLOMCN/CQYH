#include "ws_shop_protocol.h"
#include "zlib.h"
#include <algorithm>
#include <utility>

namespace cqyh::ws {
namespace {
using Bytes = std::vector<std::uint8_t>;
std::uint16_t U16(std::span<const std::uint8_t> p, std::size_t n = 0) {
    return std::uint16_t(p[n]) | (std::uint16_t(p[n + 1]) << 8);
}
std::uint32_t U32(std::span<const std::uint8_t> p, std::size_t n) {
    return std::uint32_t(p[n]) | (std::uint32_t(p[n + 1]) << 8)
        | (std::uint32_t(p[n + 2]) << 16) | (std::uint32_t(p[n + 3]) << 24);
}
void Put(Bytes& b, std::size_t at, std::uint32_t n, unsigned size) {
    for (unsigned i = 0; i < size; ++i) b[at + i] = static_cast<std::uint8_t>(n >> (i * 8));
}
Result Bad() { return {Status::Malformed, {}}; }
Result No() { return {Status::Unsupported, {}}; }
Result Remap(std::span<const std::uint8_t> p, std::uint16_t id) {
    Bytes b(p.begin(), p.end()); Put(b, 0, id, 2); return {Status::Ok, std::move(b)};
}
}

Result DecodeShopInbound(std::span<const std::uint8_t> p) {
    if (p.size() < 2) return Bad();
    switch (U16(p)) {
    case 65: {
        if (p.size() != 6) return Bad();
        auto result = Remap(p, 64); // native C2G_CHECK_NPC_SHOP_DATA
        // WS caches a transformed130-byte catalogue; its CRC cannot be compared
        // to native112-byte CRC. Ask native for the actual complete catalogue.
        Put(result.bytes, 2, 0, 4); return result;
    }
    case 49: // shopID(int32), row index(int32), quantity(uint16 WS / int16 native)
        if (p.size() != 12) return Bad();
        if (U32(p, 2) == 0 || U32(p, 2) > 0x7FFFFFFFu || U32(p, 6) > 0x7FFFFFFFu
            || U16(p, 10) == 0 || U16(p, 10) > 32767) return Bad();
        // GenerateItem creates base fields, identified state and four random
        // attributes only; these are all supported by the shared ItemRecord
        // converter. Deferred binding policies are normalized there to the
        // current bound/unbound state, while native retains their actual policy.
        return Remap(p, 48);
    case 47: // Shipping 0x140D690F0: container byte, slot byte, quantity WORD.
    case 50: // Shipping 0x140D6B890: same fields for an NPC sale.
        if (p.size() != 6) return Bad();
        if (p[2] >= 8 || U16(p, 4) == 0 || U16(p, 4) > 32767) return Bad();
        // Native bag operations validate the exact quantity and preserve their
        // level, grid, binding, trading and NPC interaction policies.
        return Remap(p, U16(p) == 47 ? 46 : 49);
    default:
        return No();
    }
}

Result EncodeShopOutbound(std::span<const std::uint8_t> p, const ShopSettings& settings) {
    if (p.size() < 2) return Bad();
    if (U16(p) != 139) return No();
    if (p.size() < 12 || p.size() > 65535 || U16(p, 2) != p.size()) return Bad();
    const auto count = U32(p, 8);
    constexpr std::size_t NativeSize = 112, WsSize = 130;
    if (count > (65535u - 12u) / NativeSize || p.size() != 12u + std::size_t(count) * NativeSize) return Bad();
    // A zero-count native cache ACK has no catalogue with which to derive the
    // transformed CRC. DecodeShopInbound asks for CRC0 to avoid this path.
    if (count == 0 || !settings.boundOnPurchase) return No();
    Bytes rows;
    rows.reserve(std::size_t(count) * WsSize);
    std::uint32_t actualCount = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto src = p.subspan(12 + i * NativeSize, NativeSize);
        const auto itemId = U32(src, 68);
        // SHOP_DATA's default row0 is a non-purchasable table placeholder.
        // Drop ONLY that exact shop0/item0 pair. Never drop an invalid row
        // belonging to a real shop: that would shift native purchase indices.
        if (U32(src, 0) == 0 && itemId == 0) continue;
        // Fixed64-byte UTF8 shop name must be terminated for the client decoder.
        if (std::find(src.begin() + 4, src.begin() + 68, 0) == src.begin() + 68) return Bad();
        if (!U32(src, 0) || U32(src, 0) > 0x7FFFFFFFu || !itemId || itemId > 0x7FFFFFFFu) return Bad();
        const auto bound = settings.boundOnPurchase(itemId);
        if (!bound) return No();
        const auto at = rows.size(); rows.resize(at + WsSize, 0);
        std::copy(src.begin(), src.end(), rows.begin() + at);
        Put(rows, at + 112, *bound ? 1 : 0, 4);
        ++actualCount;
        // Native has no activity-page/extended-shop mechanisms. Explicitly disabled
        // fields @116/120/122/126 remain0; never invent prices, stock or entitlement.
    }
    if (actualCount == 0) return No();
    uLongf compressedSize = compressBound(static_cast<uLong>(rows.size()));
    Bytes compressed(static_cast<std::size_t>(compressedSize));
    if (compress2(compressed.data(), &compressedSize, rows.data(), static_cast<uLong>(rows.size()), Z_DEFAULT_COMPRESSION) != Z_OK) return Bad();
    if (compressedSize > 65535u - 12u) return Bad();
    compressed.resize(static_cast<std::size_t>(compressedSize));
    // CRC covers the actual WS layout and its new binding metadata, not native CRC.
    auto crc = static_cast<std::uint32_t>(crc32(0, rows.data(), static_cast<uInt>(rows.size())));
    if (crc == 0) crc = 1; // WS initial cache version0 must never suppress a real catalogue.
    Bytes out(12 + compressed.size(), 0);
    Put(out, 0, 142, 2); Put(out, 2, static_cast<std::uint32_t>(out.size()), 2);
    Put(out, 4, crc, 4); Put(out, 8, actualCount, 4);
    std::copy(compressed.begin(), compressed.end(), out.begin() + 12);
    return {Status::Ok, std::move(out)};
}
}
