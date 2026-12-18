#ifndef CQYH_WALLET_EXTENSION_H
#define CQYH_WALLET_EXTENSION_H
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace cqyh { namespace wallet {
constexpr std::size_t LegacyCount = 14;
constexpr std::size_t Count = 20;
constexpr std::size_t ExtraCount = Count - LegacyCount;
constexpr std::uint32_t Magic = 0x30325743u; // CW20, little endian
#pragma pack(push, 1)
struct ExtraMoney {
    std::int64_t balance;
    std::int32_t dailyEarned, dailyUsed, weeklyEarned, weeklyUsed;
};
struct Extension {
    std::uint32_t magic;
    std::uint16_t version, count;
    ExtraMoney money[ExtraCount];
};
#pragma pack(pop)
static_assert(sizeof(ExtraMoney) == 24, "wallet record layout");
static_assert(sizeof(Extension) == 152, "wallet extension layout");
// Subtraction first: never trust an on-disk length enough to add it.
inline bool Locate(std::size_t blockSize, std::size_t headerSize,
                   std::size_t itemBytes, std::size_t& tailOffset, bool& hasTail) {
    if (blockSize < headerSize || itemBytes > blockSize - headerSize) return false;
    const std::size_t remaining = blockSize - headerSize - itemBytes;
    if (remaining != 0 && remaining != sizeof(Extension)) return false;
    tailOffset = headerSize + itemBytes;
    hasTail = remaining != 0;
    return true;
}
inline bool Valid(const Extension& e) {
    if (e.magic != Magic || e.version != 1 || e.count != ExtraCount) return false;
    for (std::size_t i=0; i<ExtraCount; ++i)
        if (e.money[i].balance < 0 || e.money[i].balance > 1000000000000LL) return false;
    return true;
}
inline bool Decode(const char* block, std::size_t blockSize, std::size_t headerSize,
                   std::size_t itemBytes, Extension& e, bool& hasTail) {
    std::size_t offset = 0;
    if (!block || !Locate(blockSize, headerSize, itemBytes, offset, hasTail)) return false;
    std::memset(&e, 0, sizeof(e));
    if (!hasTail) return true;
    std::memcpy(&e, block + offset, sizeof(e));
    return Valid(e);
}
inline void Init(Extension& e) {
    std::memset(&e, 0, sizeof(e));
    e.magic = Magic; e.version = 1; e.count = static_cast<std::uint16_t>(ExtraCount);
}
} }
#endif
