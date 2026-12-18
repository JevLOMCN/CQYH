#pragma once

// Packet quantities are positive signed16 values on the native wire. A
// non-stack item's durability is not its quantity (equipment may be worn).
namespace cqyh_item_quantity {
constexpr bool Valid(bool stack, int available, int requested) {
    return requested > 0 && requested <= 32767 &&
        (stack ? available > 0 && requested <= available : requested == 1);
}
constexpr long long StackSalePrice(int unitPrice, int requested) {
    const long long price = static_cast<long long>(unitPrice) * requested;
    return unitPrice > 0 && requested > 0 && price <= 0x7fffffffLL ? price : 0;
}
}
