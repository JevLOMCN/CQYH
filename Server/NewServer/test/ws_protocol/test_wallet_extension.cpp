#include "wallet_extension.h"
using INT64 = std::int64_t;
#include "money_def.h"
#include <array>
#include <cassert>
#include <limits>
#include <vector>
#include <iostream>
using namespace cqyh::wallet;
int main() {
    static_assert(MONEYTYPE_COUNT == Count && MONEYTYPE_ACHIEVEMENTPTS == 13);
    static_assert(MONEYTYPE_04 == 3 && MONEYTYPE_14 == 14 && MONEYTYPE_XIULUO == 19);
    Extension original; Init(original);
    for (std::size_t i=0;i<ExtraCount;++i) original.money[i] = {
        static_cast<std::int64_t>(1000000000000LL-i),
        static_cast<std::int32_t>(100+i),static_cast<std::int32_t>(200+i),
        static_cast<std::int32_t>(300+i),static_cast<std::int32_t>(400+i)};
    assert(Valid(original));
    // Header size is opaque to the policy, covering legacy item header variants.
    for (std::size_t header: {std::size_t(1),std::size_t(402),std::size_t(403)}) {
        for (std::size_t items: {std::size_t(0),std::size_t(31),std::size_t(8192)}) {
            std::vector<char> block(header+items+sizeof(Extension), '\x5a');
            std::memcpy(block.data()+header+items,&original,sizeof(original));
            Extension decoded; bool has=false;
            assert(Decode(block.data(),block.size(),header,items,decoded,has) && has);
            assert(std::memcmp(&decoded,&original,sizeof(decoded))==0);
            for(std::size_t i=0;i<header+items;++i) assert(block[i]=='\x5a');
            // Old format migrates only the added currencies to zero.
            assert(Decode(block.data(),header+items,header,items,decoded,has) && !has);
            for (const auto& m:decoded.money) assert(m.balance==0 && m.dailyEarned==0 && m.weeklyUsed==0);
            for (std::size_t cut=1;cut<sizeof(Extension);++cut)
                assert(!Decode(block.data(),header+items+cut,header,items,decoded,has));
            assert(!Decode(block.data(),block.size()+1,header,items,decoded,has));
            assert(!Decode(block.data(),header-1,header,items,decoded,has));
            assert(!Decode(block.data(),block.size(),header,std::numeric_limits<std::size_t>::max(),decoded,has));
            assert(!Decode(block.data(),block.size(),header,0xffffffffu,decoded,has));
            block[header+items]^=1;
            assert(!Decode(block.data(),block.size(),header,items,decoded,has));
        }
    }
    auto bad=original; bad.version=2; assert(!Valid(bad));
    bad=original;bad.count=5;assert(!Valid(bad));
    bad=original;bad.money[5].balance=-1;assert(!Valid(bad));
    bad.money[5].balance=1000000000001LL;assert(!Valid(bad));
    std::size_t offset=0;bool has=false;
    assert(!Locate(0,1,0,offset,has));
    std::cout<<"wallet extension migration/layout/truncation/overflow checks passed\n";
}
