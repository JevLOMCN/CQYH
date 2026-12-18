#include <Windows.h>
#include "std_type.h"
#include "g2c_message.h"
#include "c2g_message.h"
#include "ws_reputation_protocol.h"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace cqyh::ws;
int main(){
    ExternalMessage::G2C_MODIFY_REPUTATION delta{};delta.wMsg=ExternalMessage::g2c_modify_reputation;
    for(auto value:{-10000,0,251,32767})for(unsigned force=0;force<64;++force){
        delta.byForceID=static_cast<UINT8>(force);delta.nReputation=value;
        auto bytes=std::span(reinterpret_cast<const std::uint8_t*>(&delta),sizeof(delta));
        auto encoded=EncodeReputationOutbound(bytes);assert(encoded.status==Status::Ok&&encoded.bytes.size()==7&&encoded.bytes[0]==178&&encoded.bytes[2]==force);
        std::int32_t actual{};std::memcpy(&actual,encoded.bytes.data()+3,4);assert(actual==value);
        for(unsigned n=2;n<7;++n)assert(EncodeReputationOutbound(bytes.first(n)).status==Status::Malformed);
    }
    delta.byForceID=64;assert(EncodeReputationOutbound(std::span(reinterpret_cast<const std::uint8_t*>(&delta),sizeof(delta))).status==Status::Malformed);
    for(unsigned force=0;force<64;++force){
        auto in=DecodeReputationInbound(std::vector<std::uint8_t>{189,0,static_cast<std::uint8_t>(force)});
        assert(in.status==Status::Ok&&in.bytes.size()==3&&in.bytes[2]==force);
        ExternalMessage::C2G_RECEIVE_REPUTATION_AWARD request{};std::memcpy(&request,in.bytes.data(),3);
        assert(request.wMsg==ExternalMessage::c2g_receive_reputation_award&&request.byForceID==force);
    }
    for(unsigned force=64;force<256;++force)assert(DecodeReputationInbound(std::vector<std::uint8_t>{189,0,static_cast<std::uint8_t>(force)}).status==Status::Malformed);
    for(auto in: {std::vector<std::uint8_t>{}, {189}, {189,0}, {189,0,30,0}})assert(DecodeReputationInbound(in).status==Status::Malformed);
    assert(DecodeReputationInbound(std::vector<std::uint8_t>{188,0,30}).status==Status::Unsupported);
    ExternalMessage::G2C_SYNC_REPUTATION v{};v.wMsg=ExternalMessage::g2c_sync_reputation;
    v.qwActiveState=0x8000000000000001ull;v.qwAwardState=2;
    for(unsigned i=0;i<64;++i){v.ReputationTable[i].wMsg=0xabcd;v.ReputationTable[i].byForceID=static_cast<UINT8>(i);v.ReputationTable[i].shReputation=static_cast<INT16>(i==2?-10000:i);}
    auto p=std::span(reinterpret_cast<const std::uint8_t*>(&v),sizeof(v));auto r=EncodeReputationOutbound(p);
    assert(r.status==Status::Ok&&r.bytes.size()==338&&r.bytes[0]==22);
    std::uint64_t active{};std::memcpy(&active,r.bytes.data()+2,8);assert(active==v.qwActiveState);
    for(unsigned i=0;i<64;++i){std::int16_t value{};std::memcpy(&value,r.bytes.data()+21+i*5,2);assert(r.bytes[18+i*5]==0&&r.bytes[19+i*5]==0&&r.bytes[20+i*5]==i&&value==v.ReputationTable[i].shReputation);}
    for(unsigned n=2;n<p.size();++n)assert(EncodeReputationOutbound(p.first(n)).status==Status::Malformed);
    v.ReputationTable[5].byForceID=2;assert(EncodeReputationOutbound(p).status==Status::Malformed);
    v.ReputationTable[5].byForceID=64;assert(EncodeReputationOutbound(p).status==Status::Malformed);
    assert(EncodeReputationOutbound(std::vector<std::uint8_t>{0,0}).status==Status::Unsupported);
    std::cout<<"Reputation real masks/signed relation values/reserved headers/bounds passed\n";
}
