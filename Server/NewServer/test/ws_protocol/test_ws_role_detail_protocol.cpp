#include <Windows.h>
#pragma warning(push)
#pragma warning(disable:4100 4201)
#include "std_type.h"
#include "t2c_message.h"
#include "c2g_message.h"
#include "g2c_message.h"
#pragma warning(pop)
#include "ws_role_detail_protocol.h"
#include <cstring>
#include <algorithm>
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
using Bytes=std::vector<std::uint8_t>;
int main(){
 static_assert(sizeof(ExternalMessage::ATTR_DATA)==7);
 static_assert(sizeof(ExternalMessage::G2C_SYNC_ROLE_ATTR_DATA)==12);
 ExternalMessage::C2G_QUERY_ROLE_DETAIL_DATA query{};query.wMsg=20;query.dwRoleID=31;query.dwAttrCRC=123;query.dwEquipCRC=456;query.dwSpellCRC=789;query.dwSpiritCRC=987;
 Bytes q(sizeof(query));std::memcpy(q.data(),&query,sizeof(query));auto r=DecodeRoleDetailInbound(q);assert(r.status==Status::Ok&&r.bytes.size()==q.size()&&std::equal(q.begin(),q.begin()+6,r.bytes.begin())&&std::all_of(r.bytes.begin()+6,r.bytes.end(),[](auto v){return v==0;}));q.pop_back();assert(DecodeRoleDetailInbound(q).status==Status::Malformed);q.push_back(0);q[2]=0;assert(DecodeRoleDetailInbound(q).status==Status::Malformed);
 Bytes p(sizeof(ExternalMessage::G2C_SYNC_ROLE_ATTR_DATA)+3*sizeof(ExternalMessage::ATTR_DATA),0);
 ExternalMessage::G2C_SYNC_ROLE_ATTR_DATA head{};head.wMsg=34;head.wSize=static_cast<UINT16>(p.size());head.dwRoleID=31;head.nFatigue=7;std::memcpy(p.data(),&head,sizeof(head));
 ExternalMessage::ATTR_DATA attrs[3]{};attrs[0].wMsg=0xABCD;attrs[0].byAttrID=7;attrs[0].nAttrValue=0x12345678;attrs[1].wMsg=0xBCDE;attrs[1].byAttrID=27;attrs[1].nAttrValue=99;attrs[2].byAttrID=16;attrs[2].nAttrValue=17;std::memcpy(p.data()+sizeof(head),attrs,sizeof(attrs));
 r=EncodeRoleDetailOutbound(p);assert(r.status==Status::Ok&&r.bytes.size()==26&&r.bytes[2]==26&&r.bytes[4]==31&&r.bytes[8]==7);assert(r.bytes[12]==0&&r.bytes[13]==0&&r.bytes[14]==7&&r.bytes[15]==0x78&&r.bytes[18]==0x12&&r.bytes[19]==0&&r.bytes[20]==0&&r.bytes[21]==16&&r.bytes[22]==17);
 // Model actual140E62850's consumer, rather than merely mirroring encoder fields.
 std::int32_t clientCache[256]{};
 for(std::size_t off=12;off<r.bytes.size();off+=7){std::int32_t value{};std::memcpy(&value,r.bytes.data()+off+3,4);clientCache[r.bytes[off+2]]=value;}
 assert(clientCache[7]==0x12345678&&clientCache[16]==17&&clientCache[27]==0);

 attrs[2].byAttrID=7;std::memcpy(p.data()+sizeof(head),attrs,sizeof(attrs));assert(EncodeRoleDetailOutbound(p).status==Status::Malformed);attrs[2].byAttrID=16;std::memcpy(p.data()+sizeof(head),attrs,sizeof(attrs));p[2]--;assert(EncodeRoleDetailOutbound(p).status==Status::Malformed);p[2]++;p.pop_back();assert(EncodeRoleDetailOutbound(p).status==Status::Malformed);
 assert(EncodeRoleDetailOutbound(Bytes{33,0}).status==Status::Unsupported);
 std::cout<<"Role detail REAL typed ATTR_DATA7/header12/CRC/semantic-filter checks passed\n";
}
