#include "item_quantity_policy.h"
#include <cassert>
#include <cstdio>
int main() {
    using namespace cqyh_item_quantity;
    for (int available = 1; available <= 128; ++available) {
        for (int count = -1; count <= available + 1; ++count) {
            assert(Valid(true, available, count) == (count > 0 && count <= available));
            assert(Valid(false, available, count) == (count == 1));
        }
    }
    assert(!Valid(true, 0, 1));
    assert(Valid(false, 0, 1)); // worn equipment still represents one object
    assert(Valid(true, 32767, 32767));
    assert(!Valid(true, 65535, 32768));
    assert(StackSalePrice(17, 3) == 51);
    assert(StackSalePrice(0x7fffffff, 1) == 0x7fffffffLL);
    assert(StackSalePrice(0x7fffffff, 2) == 0);
    assert(StackSalePrice(-1, 1) == 0);
    assert(StackSalePrice(1, 0) == 0);
    std::puts("item quantity boundaries passed");
}
