#include "ws_doodad_protocol.h"
#include <utility>
namespace cqyh::ws {
namespace {
using Bytes = std::vector<std::uint8_t>;
std::uint16_t Word(std::span<const std::uint8_t> p, std::size_t n=0) {
    return static_cast<std::uint16_t>(p[n] | (std::uint16_t(p[n+1]) << 8));
}
Result Bad() { return {Status::Malformed,{}}; }
Result No() { return {Status::Unsupported,{}}; }
Result Remap(std::span<const std::uint8_t> p, std::uint16_t id) {
    Bytes b(p.begin(),p.end()); b[0]=static_cast<std::uint8_t>(id); b[1]=static_cast<std::uint8_t>(id>>8);
    return {Status::Ok,std::move(b)};
}
}
Result EncodeDoodadOutbound(std::span<const std::uint8_t> p) {
    if (p.size()<2) return Bad();
    switch (Word(p)) {
    case 63: // objects leaving a region, including doodads: packed DWORD IDs
        if (p.size()<4 || p.size()>65535 || Word(p,2)!=p.size() || (p.size()-4)%4) return Bad();
        return Remap(p,63);
    case 70: // open count: object ID, role ID, remaining count
        if (p.size()!=11) return Bad();
        return Remap(p,70);
    case 148: // appear: object/template, XYZ/direction, open count
        if (p.size()!=19) return Bad();
        return Remap(p,152);
    case 149: // packed list: length word and zero or more complete 17-byte rows
        if (p.size()<4 || p.size()>65535 || Word(p,2)!=p.size() || (p.size()-4)%17) return Bad();
        return Remap(p,153);
    case 150: // begin: role ID, object ID, duration
        if (p.size()!=12) return Bad();
        return Remap(p,154);
    case 151: // end: role ID, object ID, interruption flag
        if (p.size()!=11 || p[10]>1) return Bad();
        return Remap(p,155);
    default: return No();
    }
}
Result DecodeDoodadInbound(std::span<const std::uint8_t> p) {
    if (p.size()<2) return Bad();
    if (Word(p)!=116) return No();
    if (p.size()!=6) return Bad();
    return Remap(p,78);
}
}
