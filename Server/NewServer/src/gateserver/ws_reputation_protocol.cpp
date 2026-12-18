#include <Windows.h>
#include "std_type.h"
#include "g2c_message.h"
#include "c2g_message.h"
#include "npc_def.h"
#include "ws_reputation_protocol.h"
#include <cstring>
namespace cqyh::ws {
Result DecodeReputationInbound(std::span<const std::uint8_t> p){
    if(p.size()<2)return {Status::Malformed,{}};
    if((unsigned(p[0])|(unsigned(p[1])<<8))!=189)return {Status::Unsupported,{}};
    // Pinned Shipping F18AB9 -> D352D0: ushort0xBD + byteForceID, size3.
    static_assert(sizeof(ExternalMessage::C2G_RECEIVE_REPUTATION_AWARD)==3);
    if(p.size()!=3||p[2]>=MAX_NPC_FORCE_ID)return {Status::Malformed,{}};
    ExternalMessage::C2G_RECEIVE_REPUTATION_AWARD v{};
    v.wMsg=ExternalMessage::c2g_receive_reputation_award;v.byForceID=p[2];
    std::vector<std::uint8_t> bytes(sizeof(v));std::memcpy(bytes.data(),&v,sizeof(v));
    return {Status::Ok,std::move(bytes)};
}
Result EncodeReputationOutbound(std::span<const std::uint8_t> p){
    if(p.size()<2)return {Status::Malformed,{}};
    const auto id=unsigned(p[0])|(unsigned(p[1])<<8);
    if(id==ExternalMessage::g2c_modify_reputation){
        // Actual Shipping registers D42870 at handler+990; known97 at+708
        // proves tablebase400 => WS178. Handler reads force+2/int32+3.
        static_assert(sizeof(ExternalMessage::G2C_MODIFY_REPUTATION)==7);
        if(p.size()!=7||p[2]>=MAX_NPC_FORCE_ID)return {Status::Malformed,{}};
        std::vector<std::uint8_t> bytes(p.begin(),p.end());bytes[0]=178;bytes[1]=0;
        return {Status::Ok,std::move(bytes)};
    }
    if(id!=ExternalMessage::g2c_sync_reputation)return {Status::Unsupported,{}};
    static_assert(MAX_NPC_FORCE_ID==64&&sizeof(ExternalMessage::REPUTATION_INFO)==5);
    static_assert(sizeof(ExternalMessage::G2C_SYNC_REPUTATION)==338);
    if(p.size()!=sizeof(ExternalMessage::G2C_SYNC_REPUTATION))return {Status::Malformed,{}};
    ExternalMessage::G2C_SYNC_REPUTATION source{};std::memcpy(&source,p.data(),sizeof(source));
    std::vector<std::uint8_t> b(p.begin(),p.end());
    // Reference WS22 writes the same two masks and64 entries, each containing
    // a reserved ushort, real force ID and signed reputation. Never substitute
    // hardcoded hostile values or convert every monster into an enemy.
    b[0]=22;b[1]=0;bool seen[64]{};
    for(unsigned i=0;i<64;++i){
        const auto force=source.ReputationTable[i].byForceID;
        if(force>=64||seen[force])return {Status::Malformed,{}};seen[force]=true;
        b[18+i*5]=0;b[19+i*5]=0;
    }
    return {Status::Ok,std::move(b)};
}
}
