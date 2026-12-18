#include "ws_role_lifecycle_protocol.h"
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
int main() {
    for(unsigned id:{1003,1004,1005}) {
        std::vector<std::uint8_t> p{static_cast<std::uint8_t>(id),static_cast<std::uint8_t>(id>>8),0x34,0x12,0,0};
        auto result=DecodeRoleLifecycleInbound(p);
        assert(result.status==Status::Ok && result.bytes==p);
        for(unsigned n=2;n<6;++n)assert(DecodeRoleLifecycleInbound(std::span(p).first(n)).status==Status::Malformed);
        p.push_back(0);assert(DecodeRoleLifecycleInbound(p).status==Status::Malformed);
        p.resize(6);p[2]=p[3]=0;assert(DecodeRoleLifecycleInbound(p).status==Status::Malformed);
    }
    for(unsigned id:{1006,1007,1008}) {
        std::vector<std::uint8_t> p{static_cast<std::uint8_t>(id),static_cast<std::uint8_t>(id>>8),0x78,0x56,0x34,0x12};
        auto result=EncodeRoleLifecycleOutbound(p);
        assert(result.status==Status::Ok && result.bytes==p);
        for(unsigned n=2;n<6;++n)assert(EncodeRoleLifecycleOutbound(std::span(p).first(n)).status==Status::Malformed);
        p.push_back(0);assert(EncodeRoleLifecycleOutbound(p).status==Status::Malformed);
    }
    assert(DecodeRoleLifecycleInbound(std::vector<std::uint8_t>{0xee,3,1,0,0,0}).status==Status::Unsupported); // select1006 remains separate
    assert(EncodeRoleLifecycleOutbound(std::vector<std::uint8_t>{0xed,3,1,0,0,0}).status==Status::Unsupported); // create1005 remains separate
    assert(DecodeRoleLifecycleInbound(std::vector<std::uint8_t>{3}).status==Status::Malformed);
    std::cout<<"Role lifecycle exact IDs/role preservation/ACK framing/isolation passed\n";
}
