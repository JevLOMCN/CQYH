#pragma once
#include "ws_protocol.h"
#include <array>
namespace cqyh::ws {
struct RuneRefinementState {
    bool pending=false,ready=false;
    std::uint8_t container=0,slot=0;
    std::array<std::uint16_t,2> runes{};
    void Request(std::uint8_t c,std::uint8_t s){pending=true;ready=false;container=c;slot=s;runes={};}
    void Reset(){pending=ready=false;runes={};}
};
struct InventorySettings {
    // Uses the same bounded ItemRecord converter as initial WS bag17/equip35.
    // The converter returns a raw WS item record, not a framed packet; used is
    // the exact count of native input bytes consumed.
    std::function<Result(std::span<const std::uint8_t>,std::size_t& used)> encodeItemRecord;
    RuneRefinementState* refinement=nullptr;
};
// WS44 moves/equips/unequips through the original native item-bag checks.
Result DecodeInventoryInbound(std::span<const std::uint8_t> wire);
Result EncodeInventoryOutbound(std::span<const std::uint8_t> nativePacket, const InventorySettings& settings);
}
