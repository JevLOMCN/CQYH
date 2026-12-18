#include "candidate/ws_talent_protocol.h"
#include "candidate/ws_talent_policy.h"
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
int main(){
 for(std::uint16_t id:{257,258,259}){std::vector<std::uint8_t> p(id==258?6:10);p[0]=std::uint8_t(id);p[1]=std::uint8_t(id>>8);auto r=DecodeTalentInbound(p);assert(r.status==Status::Ok&&r.bytes.size()==p.size()+4&&r.bytes[0]==254&&r.bytes[1]==1);p[2]=6;assert(DecodeTalentInbound(p).status==Status::Malformed);p[2]=255;p[3]=255;p[4]=255;p[5]=255;assert(DecodeTalentInbound(p).status==Status::Malformed);p[2]=0;p[3]=0;p[4]=0;p[5]=0;p.pop_back();assert(DecodeTalentInbound(p).status==Status::Malformed);}
 cqyh::talent::State state;for(auto p:{state.Snapshot(42),state.Acknowledge(0)}){std::vector<std::uint8_t> native{254,1,std::uint8_t(p.size()+4),0};native.insert(native.end(),p.begin(),p.end());auto r=EncodeTalentOutbound(native);assert(r.status==Status::Ok&&r.bytes==p);native.push_back(0);assert(EncodeTalentOutbound(native).status==Status::Malformed);}
 assert(DecodeTalentInbound(std::vector<std::uint8_t>{0,0}).status==Status::Unsupported);
 std::vector<std::uint8_t> query{21,0,42,0,0,0},power{86,0,42,0,0,0,99,0,0,0};assert(DecodeTalentInbound(query).bytes==query);assert(EncodeTalentOutbound(power).bytes==power);query[2]=0;power.pop_back();assert(DecodeTalentInbound(query).status==Status::Malformed);assert(EncodeTalentOutbound(power).status==Status::Malformed);
 std::vector<std::uint8_t> ext{254,1,11,0,77,0,85,210,0,0,0};assert(EncodeTalentOutbound(ext).status==Status::Ok);ext[6]=65;assert(EncodeTalentOutbound(ext).status==Status::Malformed);
 std::cout<<"PASS talent Gate codec: 257/258/259 strict lengths and signed-range rejection, native510, 360/361 exact layouts\n";
}
