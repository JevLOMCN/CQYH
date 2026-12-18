#pragma once
#include <cstdint>
#include <cstring>

// Kept in the existing 32-byte billing identifier; never confuse a local
// escrow with an externally frozen OA balance after restarting Manage.
namespace WsExchange {
inline constexpr char LocalBilling[] = "WSLOCAL0000000000000000000000000";
static_assert(sizeof(LocalBilling) == 33);
inline bool Local(const char* billing) {
    return billing && std::strcmp(billing, LocalBilling) == 0;
}
inline bool Valid(unsigned type, int price, int count) {
    return (type == 1 || type == 2) && price > 0 && count > 0 &&
        std::int64_t(count) * 10000 <= 2000000000 &&
        std::int64_t(price) * count <= 2000000000;
}
inline int Tax(int total) {
    return static_cast<int>((std::int64_t(total) * 2 + 99) / 100);
}
}
