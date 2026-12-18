#include "ws_shop_protocol.h"
#include "zlib.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
using namespace cqyh::ws;
using Bytes = std::vector<std::uint8_t>;
static unsigned checks = 0;
static void Check(bool ok, const char* name) { ++checks; if (!ok) { std::cerr << "FAIL " << name << '\n'; std::exit(1); } }
static void Put(Bytes& b, unsigned at, std::uint32_t n, unsigned size = 4) {
    for (unsigned i = 0; i < size; ++i) b[at + i] = static_cast<std::uint8_t>(n >> (8 * i));
}
static std::uint32_t Get(const Bytes& b, unsigned at, unsigned size = 4) {
    std::uint32_t n = 0; for (unsigned i = 0; i < size; ++i) n |= std::uint32_t(b[at + i]) << (8 * i); return n;
}
static Bytes Catalogue(unsigned count) {
    Bytes b(12 + count * 112, 0); Put(b, 0, 139, 2); Put(b, 2, static_cast<unsigned>(b.size()), 2);
    Put(b, 4, 0xDEADBEEFu); Put(b, 8, count);
    for (unsigned i = 0; i < count; ++i) {
        const auto at = 12 + i * 112;
        Put(b, at, i % 2 ? 5000 : 1000); b[at + 4] = 'S'; b[at + 5] = '0'; // Real UTF8 name bytes.
        Put(b, at + 68, 100 + i); Put(b, at + 72, 5); Put(b, at + 76, 1); Put(b, at + 80, 1234);
        Put(b, at + 84, 0xFFFFFFFFu); Put(b, at + 92, 0xFFFFFFFFu); Put(b, at + 108, 2);
    }
    return b;
}
static Bytes Inflate(const Result& r) {
    Bytes b(std::size_t(Get(r.bytes, 8)) * 130); uLongf length = static_cast<uLongf>(b.size());
    Check(uncompress(b.data(), &length, r.bytes.data() + 12, static_cast<uLong>(r.bytes.size() - 12)) == Z_OK && length == b.size(), "Shipping142 decompression contract"); return b;
}
int main() {
    const ShopSettings settings{[](std::uint32_t id) -> std::optional<bool> { return (id % 2) != 0; }};
    for (auto crc : {0u, 1u, 0xFFFFFFFFu, 0xDEADBEEFu}) {
        Bytes b(6); Put(b, 0, 65, 2); Put(b, 2, crc);
        const auto r = DecodeShopInbound(b);
        Check(r.status == Status::Ok && r.bytes == Bytes({64, 0, 0, 0, 0, 0}), "query always uses native version namespace");
    }
    for (unsigned size = 0; size < 10; ++size) {
        Bytes b(size); if (size >= 2) Put(b, 0, 65, 2);
        Check(DecodeShopInbound(b).status == (size == 6 ? Status::Ok : Status::Malformed), "query exact size");
    }
    Bytes buy(12); Put(buy, 0, 49, 2); Put(buy, 2, 5000); Put(buy, 6, 7); Put(buy, 10, 10, 2);
    auto r = DecodeShopInbound(buy);
    auto expectedBuy=buy;expectedBuy[0]=48;
    Check(r.status == Status::Ok && r.bytes==expectedBuy, "purchase preserves actual shop row and quantity for native business checks");
    for (auto count : {0u, 32768u, 65535u}) { auto b = buy; Put(b, 10, count, 2); Check(DecodeShopInbound(b).status == Status::Malformed, "quantity signed narrowing denied"); }
    for (auto id : {0u, 0xFFFFFFFFu}) { auto b = buy; Put(b, 2, id); Check(DecodeShopInbound(b).status == Status::Malformed, "shop ID domain"); }
    auto badIndex = buy; Put(badIndex, 6, 0x80000000u); Check(DecodeShopInbound(badIndex).status == Status::Malformed, "negative row index");
    for (auto id : {47, 50}) {
        const auto wireId = static_cast<std::uint8_t>(id);
        const auto nativeId = static_cast<std::uint8_t>(id == 47 ? 46 : 49);
        Check(DecodeShopInbound(Bytes{wireId, 0, 1, 3, 1, 0}).bytes == Bytes{nativeId, 0, 1, 3, 1, 0}, "item quantity preserved");
        Check(DecodeShopInbound(Bytes{wireId, 0, 1, 3, 255, 127}).bytes == Bytes{nativeId, 0, 1, 3, 255, 127}, "signed16 maximum preserved");
        Check(DecodeShopInbound(Bytes{wireId, 0, 1, 3, 0, 0}).status == Status::Malformed, "zero is not full stack sentinel");
        Check(DecodeShopInbound(Bytes{wireId, 0, 1, 3, 0, 128}).status == Status::Malformed, "quantity signed overflow refused");
        Check(DecodeShopInbound(Bytes{wireId, 0, 8, 3, 1, 0}).status == Status::Malformed, "invalid container refused");
        Check(DecodeShopInbound(Bytes{wireId, 0, 1, 3, 1}).status == Status::Malformed, "truncation refused");
        Check(DecodeShopInbound(Bytes{wireId, 0, 1, 3, 1, 0, 0}).status == Status::Malformed, "suffix refused");
    }
    Check(DecodeShopInbound(Bytes{50, 0, 1, 3, 0, 0}).status == Status::Malformed, "sell quantity validation");
    Check(DecodeShopInbound(Bytes{51, 0}).status == Status::Unsupported, "buyback requires existing item record adapter");
    for (unsigned count : {1u, 2u, 31u, 585u}) {
        auto source = Catalogue(count); auto encoded = EncodeShopOutbound(source, settings);
        Check(encoded.status == Status::Ok && Get(encoded.bytes, 0, 2) == 142 && Get(encoded.bytes, 2, 2) == encoded.bytes.size(), "142 bounded flex header");
        Check(Get(encoded.bytes, 8) == count && Get(encoded.bytes, 4) != 0, "actual count and nonzero transformed CRC");
        auto rows = Inflate(encoded);
        for (unsigned i = 0; i < count; ++i) {
            Check(std::equal(source.begin() + 12 + i * 112, source.begin() + 12 + (i + 1) * 112, rows.begin() + i * 130), "all native goods prices restrictions names and order preserved");
            Check(Get(rows, i * 130 + 112) == ((100 + i) % 2), "binding comes from authoritative resolver");
            Check(std::all_of(rows.begin() + i * 130 + 116, rows.begin() + (i + 1) * 130, [](auto value) { return value == 0; }), "native absent extended shop features disabled");
        }
        Check(EncodeShopOutbound(source, settings).bytes == encoded.bytes, "stable cache CRC and compression");
        auto changed = source; changed[12 + 80] ^= 1;
        Check(Get(EncodeShopOutbound(changed, settings).bytes, 4) != Get(encoded.bytes, 4), "real price change invalidates cache");
        auto shortRecord = source; shortRecord.pop_back(); Put(shortRecord, 2, static_cast<unsigned>(shortRecord.size()), 2);
        Check(EncodeShopOutbound(shortRecord, settings).status == Status::Malformed, "truncated row rejected despite forged size");
    }
    auto one = Catalogue(1);
    // Real runtime regression: 487 native records include SHOP_DATA's default
    // shop0/item0 row. It has no index in any purchasable shop's item list.
    auto runtime = Catalogue(487); Put(runtime, 12, 0); Put(runtime, 12 + 68, 0);
    auto filtered = EncodeShopOutbound(runtime, settings);
    Check(filtered.status == Status::Ok && Get(filtered.bytes, 8) == 486, "runtime487 placeholder yields486 actual goods");
    auto filteredRows = Inflate(filtered);
    for (unsigned i = 1; i < 487; ++i)
        Check(std::equal(runtime.begin() + 12 + i * 112, runtime.begin() + 12 + (i + 1) * 112, filteredRows.begin() + (i - 1) * 130), "runtime goods and per-shop order remain byte exact");
    auto cleanRuntime = runtime; cleanRuntime.erase(cleanRuntime.begin() + 12, cleanRuntime.begin() + 124);
    Put(cleanRuntime, 2, static_cast<unsigned>(cleanRuntime.size()), 2); Put(cleanRuntime, 8, 486);
    Check(EncodeShopOutbound(cleanRuntime, settings).bytes == filtered.bytes, "CRC count and compression derive only from actual goods");
    // Placeholder between two entries in the same shop must not change their
    // original native shop-local indices. Interleaved other shop also stays ordered.
    auto middle = Catalogue(4); Put(middle, 12 + 112, 0); Put(middle, 12 + 112 + 68, 0);
    auto middleResult = EncodeShopOutbound(middle, settings); auto middleRows = Inflate(middleResult);
    Check(Get(middleResult.bytes, 8) == 3 && Get(middleRows, 0) == 1000 && Get(middleRows, 130) == 1000
        && Get(middleRows, 260) == 5000 && Get(middleRows, 68) == 100 && Get(middleRows, 130 + 68) == 102
        && Get(middleRows, 260 + 68) == 103, "placeholder removal preserves both shop-local purchase order and adjacent goods");
    auto badMiddle = Catalogue(3); Put(badMiddle, 12 + 112 + 68, 0);
    Check(EncodeShopOutbound(badMiddle, settings).status == Status::Malformed, "invalid real shop row cannot be filtered and shift indices");
    auto badZeroShop = one; Put(badZeroShop, 12, 0);
    Check(EncodeShopOutbound(badZeroShop, settings).status == Status::Malformed, "shop0 positive item is not recognized placeholder");
    auto onlyPlaceholder = one; Put(onlyPlaceholder, 12, 0); Put(onlyPlaceholder, 12 + 68, 0);
    Check(EncodeShopOutbound(onlyPlaceholder, settings).status == Status::Unsupported, "placeholder only never becomes successful fabricated catalogue");
    Check(EncodeShopOutbound(one, {}).status == Status::Unsupported, "missing authoritative item resolver denied");
    Check(EncodeShopOutbound(one, ShopSettings{[](auto) -> std::optional<bool> { return {}; }}).status == Status::Unsupported, "unknown item never assigned guessed binding");
    Check(EncodeShopOutbound(Catalogue(0), settings).status == Status::Unsupported, "native cache ACK never guessed into WS cache namespace");
    auto extra = one; extra.push_back(0); Put(extra, 2, static_cast<unsigned>(extra.size()), 2);
    Check(EncodeShopOutbound(extra, settings).status == Status::Malformed, "extra row bytes rejected");
    auto huge = one; Put(huge, 8, 0xFFFFFFFFu); Check(EncodeShopOutbound(huge, settings).status == Status::Malformed, "count overflow bounded before allocation");
    auto name = one; std::fill(name.begin() + 16, name.begin() + 80, 'a'); Check(EncodeShopOutbound(name, settings).status == Status::Malformed, "unterminated fixed name rejected");
    auto invalidItem = one; Put(invalidItem, 80, 0); Check(EncodeShopOutbound(invalidItem, settings).status == Status::Malformed, "invalid item ID rejected");
    for (unsigned size = 0; size < 12; ++size) { Bytes b(size); if (size >= 2) Put(b, 0, 139, 2); Check(EncodeShopOutbound(b, settings).status == Status::Malformed, "short catalogue header"); }
    Check(EncodeShopOutbound(Bytes{142, 0}, settings).status == Status::Unsupported, "WS not rewritten twice");
    Check(EncodeShopOutbound(Bytes{1, 0}, settings).status == Status::Unsupported, "unrelated outbound rejected");
    std::cout << "PASS " << checks << " shop protocol checks; no real transactions or sockets\n";
}
