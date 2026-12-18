#include "ws_route_protocol.h"
#include <cstdlib>
#include <iostream>
using namespace cqyh::ws;
using Bytes = std::vector<std::uint8_t>;
static unsigned checks = 0;
static void Check(bool ok, const char* message) {
    ++checks;
    if (!ok) { std::cerr << "FAIL " << message << '\n'; std::exit(1); }
}
static void Set16(Bytes& p, unsigned at, unsigned value) {
    p[at] = static_cast<std::uint8_t>(value); p[at + 1] = static_cast<std::uint8_t>(value >> 8);
}
static Bytes Native(unsigned count) {
    Bytes b(10 + 5 * count, 0); Set16(b, 0, 538); Set16(b, 2, static_cast<unsigned>(b.size())); Set16(b, 4, count);
    b[6] = 142; // Real map field is opaque here, never hardcoded by adapter.
    for (unsigned i = 0; i < count; ++i) {
        b[10 + i * 5] = static_cast<std::uint8_t>(i + 1); b[13 + i * 5] = 3; // group bits
        b[14 + i * 5] = static_cast<std::uint8_t>(i % 4);
    }
    return b;
}
int main() {
    auto query = DecodeRouteInbound(Bytes{18, 2});
    Check(query.status == Status::Ok && query.bytes == Bytes({19, 2}), "530->531 real MS query");
    for (unsigned n = 0; n < 9; ++n) {
        Bytes b(n); if (n >= 2) Set16(b, 0, 530);
        Check(DecodeRouteInbound(b).status == (n == 2 ? Status::Ok : Status::Malformed), "query exact length");
    }
    for (unsigned index = 0; index < 256; ++index) {
        auto r = DecodeRouteInbound(Bytes{134, 0, static_cast<std::uint8_t>(index)});
        Check(r.status == Status::Ok && r.bytes == Bytes({96, 0, static_cast<std::uint8_t>(index)}), "switch preserves byte for native validation");
    }
    Check(DecodeRouteInbound(Bytes{134, 0}).status == Status::Malformed, "short switch");
    Check(DecodeRouteInbound(Bytes{134, 0, 1, 0}).status == Status::Malformed, "long switch");
    Check(DecodeRouteInbound(Bytes{19, 2}).status == Status::Unsupported, "native query ID not guessed inbound");
    Check(DecodeRouteInbound(Bytes{1, 0}).status == Status::Unsupported, "unrelated inbound");
    for (unsigned count = 0; count <= 32; ++count) {
        auto source = Native(count); auto expected = source; Set16(expected, 0, 543);
        auto r = EncodeRouteOutbound(source);
        Check(r.status == Status::Ok && r.bytes == expected && r.packets.empty(), "exact actual route count and all states/group bits survive");
        if (count) {
            auto shortPacket = source; shortPacket.pop_back();
            Check(EncodeRouteOutbound(shortPacket).status == Status::Malformed, "truncated actual line record");
            Set16(shortPacket, 2, static_cast<unsigned>(shortPacket.size()));
            Check(EncodeRouteOutbound(shortPacket).status == Status::Malformed, "truncation with forged length");
        }
        source.push_back(0); Set16(source, 2, static_cast<unsigned>(source.size()));
        Check(EncodeRouteOutbound(source).status == Status::Malformed, "trailing partial record");
    }
    auto actualOne = Native(1); Set16(actualOne, 4, 2);
    Check(EncodeRouteOutbound(actualOne).status == Status::Malformed, "reference template count one-record bug rejected");
    auto wrongSize = Native(2); Set16(wrongSize, 2, 10);
    Check(EncodeRouteOutbound(wrongSize).status == Status::Malformed, "flex size mismatch");
    Check(EncodeRouteOutbound(Native(33)).status == Status::Malformed, "bounded route count");
    auto state = Native(1); state[14] = 4;
    Check(EncodeRouteOutbound(state).status == Status::Malformed, "undefined route state");
    for (unsigned n = 0; n < 10; ++n) {
        Bytes b(n); if (n >= 2) Set16(b, 0, 538);
        Check(EncodeRouteOutbound(b).status == Status::Malformed, "truncated ack header");
    }
    Check(EncodeRouteOutbound(Bytes{31, 2}).status == Status::Unsupported, "WS ack not rewritten again");
    Check(EncodeRouteOutbound(Bytes{1, 0}).status == Status::Unsupported, "unrelated outbound");
    std::cout << "PASS " << checks << " route protocol checks; no sockets or services used\n";
}
