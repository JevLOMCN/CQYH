#include "../../NewServer/inc/gameworld/ws_loot_filter.h"
#include <cassert>
#include <cstdio>
#include <algorithm>
using cqyh::pickup::LootFilter;
int main() {
    for (unsigned groups: {1120u,1536u}) {
        for (unsigned mask=0; mask<4; ++mask) {
            unsigned char data[384]{};
            if (mask&1) data[613/8]|=1<<(613%8); // 303, 308
            if (mask&2) data[614/8]|=1<<(614%8); // 323
            LootFilter before,after;
            char saved[392];
            bool valuable=false;
            assert(before.apply(groups,data,groups/4));
            assert(after.restore(saved,before.save(saved,sizeof saved)));
            assert(after.allows(613,valuable)==bool(mask&1));
            assert(after.allows(614,valuable)==bool(mask&2));
            assert(!valuable);
        }
        unsigned char raw[384]{};
        auto mark=[&](unsigned n){raw[n/8]|=1u<<(n%8);};
        mark(723); mark(723+groups); mark(groups-1); mark(613+groups);
        LootFilter role, other;
        bool rare=false;
        assert(!role.allows(613,rare));
        assert(role.apply(groups,raw,groups/4));
        assert(!role.apply(groups,raw,groups/4-1));
        assert(!role.apply(0,raw,0));
        assert(!role.allows(613,rare) && !rare);
        assert(role.allows(723,rare) && rare);
        assert(!other.allows(723,rare));
        char db[512];
        std::fill_n(db,512,'*');
        unsigned n=8+groups/4;
        assert(!role.save(db+100,n-1) && db[100]=='*');
        assert(role.save(db+100,n)==n && db[99]=='*' && db[100+n]=='*');
        assert(other.restore(db+100,n) && other.groups()==groups);
        for (unsigned i=0;i<=groups;++i) {
            rare=false;
            assert(other.allows(i,rare)==(i==723 || i==groups-1));
            assert(rare==(i==723));
        }
        mark(613);
        assert(role.apply(groups,raw,groups/4));
        assert(role.allows(613,rare) && !other.allows(613,rare));
        assert(role.save(db,n)==n && other.restore(db,n) && other.allows(613,rare));
        for(unsigned j=0;j<n;++j)assert(!other.restore(db,j)&&!other.groups());
        assert(!other.restore(db,n+1));
        db[0]=0;
        assert(!other.restore(db,n));
        std::fill_n(raw,384,0);
        assert(role.apply(groups,raw,groups/4) && role.save(db,n)==n && other.restore(db,n));
        assert(other.groups()==groups && !other.allows(613,rare));
    }
    puts("PASS 1120/1536 group filters, 613/614 independent, role isolation, relog, empty, invalid, size limit");
}
