#include "../../NewServer/inc/gameworld/ws_pickup_policy.h"
#include "../../NewServer/inc/gameworld/ws_battle_policy.h"
#include "../../NewServer/inc/gameworld/ws_hunt_path.h"
#include <cassert>
#include <cstdio>
using namespace cqyh::pickup;
int main(){
    constexpr Scope role{2505,42,93,16777217};
    constexpr unsigned ttl=48;
    constexpr int ok=0,missing=1;
    // Six observed IDs, simulated first winner in each order.
    for(unsigned low:{0x0au,0x08u,0x0eu,0x11u,0x12u,0x15u}){
        const auto id=0x50000000u|low;
        for(auto first:{Source::Client,Source::Auto}){
            Receipts r;
            int credits=0;
            auto grant=[&](){++credits;return ok;};
            assert(r.submit(role,id,first,10,ttl,true,ok,missing,grant).status==Status::Applied);
            for(unsigned f=10;f<10+ttl;f++){
                auto event=r.submit(role,id,first==Source::Client?Source::Auto:Source::Client,
                    f,ttl,false,ok,missing,grant);
                assert(event.first==first&&event.status==Status::Duplicate&&event.code==ok&&credits==1);
            }
            assert(r.submit(role,id,first,10+ttl,ttl,false,ok,missing,grant).code==missing);
            assert(credits==1);
        }
    }
    // A rejection cannot stand in for a pickup. Native error codes propagate.
    for(int denial:{2,3,4,5}){
        Receipts r;
        auto fail=[&](){return denial;};
        assert(r.submit(role,9,Source::Auto,1,ttl,true,ok,missing,fail).code==denial);
        assert(r.submit(role,9,Source::Client,2,ttl,false,ok,missing,fail).code==missing);
    }
    for(auto other:{Scope{2506,42,93,16777217},Scope{2505,43,93,16777217},
                    Scope{2505,42,102,16777217},Scope{2505,42,93,16777218}}){
        Receipts r;
        auto grant=[](){return 0;};
        r.submit(role,9,Source::Auto,1,ttl,true,ok,missing,grant);
        assert(r.submit(other,9,Source::Client,2,ttl,false,ok,missing,grant).status==Status::Missing);
    }
    Receipts r;auto grant=[](){return 0;};
    for(unsigned i=1;i<=100000;++i)
        assert(r.submit(role,i,Source::Auto,1,ttl,true,ok,missing,grant).status==Status::Applied);
    assert(r.submit(role,1,Source::Client,2,ttl,false,ok,missing,grant).code==missing);
    assert(r.submit(role,100000,Source::Client,2,ttl,true,ok,missing,[](){return 7;}).code==7);
    assert(r.submit(role,100000,Source::Client,3,ttl,false,ok,missing,grant).code==missing);
    // Scene 93: the two adjacent cells are flat. A temporary occupant
    // keeps the destination out of the search until the next decision.
    using namespace cqyh::hunt;
    static Search s;
    Cell here{1094,283,489},potion{1094,284,489},next{};
    Wait wait;
    unsigned occupants=1;
    auto terrain=[&](Cell& c){
        if(c.x<1093||c.x>1095||c.y<282||c.y>285)return false;
        c.z=c.x==1095?490:489;
        return c.x!=1094||c.y!=284||!Occupied(occupants,false);
    };
    assert(!s.next(here,potion,1094,283,terrain,next));
    assert(wait.defer(9,100,24)&&wait.defer(9,121,24));
    occupants=0;
    assert(s.next(here,potion,1094,283,terrain,next)&&next.x==1094&&next.y==284);
    assert(!wait.defer(9,124,24)&&wait.defer(8,124,24));
    assert(!Occupied(1,true)&&Occupied(2,true)&&Occupied(1,false)&&!Occupied(0,false));
    cqyh::battle::Options o{};o.loot=true;
    for(bool fight:{false,true}){
        o.fightFirst=fight;
        assert(cqyh::battle::LootWins(o,0,1));
        assert(cqyh::battle::LootWins(o,1,2));
        assert(!cqyh::battle::LootWins(o,2,1));
        assert(cqyh::battle::LootWins(o,2,2)==!fight);
        assert(cqyh::battle::LootWins(o,0,-1));
    }
    std::printf("PASS pickup: 6 IDs x 2 orders, 100000 bounded inserts, %zu bytes, scene 93 occupied/free, ties\n",sizeof(r));
}
