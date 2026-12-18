#include "ws_route_protocol.h"
#include <utility>

namespace cqyh::ws {
namespace {
std::uint16_t U16(std::span<const std::uint8_t> p, std::size_t n = 0) {
    return std::uint16_t(p[n]) | (std::uint16_t(p[n + 1]) << 8);
}
Result Bad() { return {Status::Malformed, {}}; }
Result No() { return {Status::Unsupported, {}}; }
Result Remap(std::span<const std::uint8_t> p, std::uint16_t id) {
    std::vector<std::uint8_t> b(p.begin(), p.end());
    b[0] = static_cast<std::uint8_t>(id); b[1] = static_cast<std::uint8_t>(id >> 8);
    return {Status::Ok, std::move(b)};
}
}

Result DecodeRouteInbound(std::span<const std::uint8_t> wire) {
    if (wire.size() < 2) return Bad();
    switch (U16(wire)) {
    case 530: // WS query -> native C2M_QUERY_LINE_REQ; route to MS, not GS.
        if (wire.size() != 2) return Bad();
        return Remap(wire, 531);
    case 134: // WS switch -> native C2G_CHANGE_LINE, uint8 index preserved.
        if (wire.size() != 3) return Bad();
        // Do not silently substitute a nearby line or bypass native JumpTo validation.
        return Remap(wire, 96);
    default:
        return No();
    }
}

Result EncodeRouteOutbound(std::span<const std::uint8_t> p) {
    if (p.size() < 2) return Bad();
    if (U16(p) != 538) return No(); // Native M2C_QUERY_LINE_ACK only.
    // Shipping543: uint16 ID,size,count; uint32 map; repeated uint32 sceneID,uint8 state.
    // The reference C# writes one record with a template count: do NOT reproduce that
    // overread. Require the actual MS count and exact native flex-message byte length.
    if (p.size() < 10 || p.size() > 65535 || U16(p, 2) != p.size()) return Bad();
    const auto count = U16(p, 4);
    if (count > 32 || p.size() != 10u + std::size_t(count) * 5u) return Bad();
    for (std::size_t i = 0; i < count; ++i)
        if (p[10 + i * 5 + 4] > 3) return Bad();
    // Preserve IDs (including group bits), map, order and native state0..3 exactly.
    // Shipping skips state0; never advertise invalid/unavailable routes as ready.
    return Remap(p, 543);
}
}
