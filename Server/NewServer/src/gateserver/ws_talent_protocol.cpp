#include "ws_talent_protocol.h"
#include <algorithm>
namespace cqyh::ws { namespace {
unsigned Read(std::span<const std::uint8_t> p,unsigned at,unsigned count){unsigned n=0;for(unsigned i=0;i<count;++i)n|=unsigned(p[at+i])<<(8*i);return n;}
void Put(std::vector<std::uint8_t>& p,unsigned at,unsigned value,unsigned count){for(unsigned i=0;i<count;++i)p[at+i]=std::uint8_t(value>>(8*i));}
}
Result DecodeTalentInbound(std::span<const std::uint8_t> p){
 if(p.size()<2)return {Status::Malformed,{}};auto id=Read(p,0,2);
 // Both native and reference use query21/6B and power86/10B unchanged.
 if(id==21){if(p.size()!=6||!Read(p,2,4))return {Status::Malformed,{}};return {Status::Ok,std::vector<std::uint8_t>(p.begin(),p.end())};}
 if(id==102||id==209){
    if(p.size()!=(id==102?12u:6u))return {Status::Malformed,{}};
    std::vector<std::uint8_t> b(p.size()+4);
    Put(b,0,NativeTalentMessage,2);Put(b,2,unsigned(b.size()),2);
    std::copy(p.begin(),p.end(),b.begin()+4);return {Status::Ok,std::move(b)};
 }
 if(id<257||id>259)return {Status::Unsupported,{}};
 if(p.size()!=(id==258?6:10)||Read(p,2,4)>6||(id==259&&Read(p,6,4)>2))return {Status::Malformed,{}};
 std::vector<std::uint8_t> b(p.size()+4);Put(b,0,NativeTalentMessage,2);Put(b,2,unsigned(b.size()),2);std::copy(p.begin(),p.end(),b.begin()+4);return {Status::Ok,std::move(b)};
}
Result EncodeTalentOutbound(std::span<const std::uint8_t> p){
 if(p.size()<2)return {Status::Malformed,{}};
 if(Read(p,0,2)==86){if(p.size()!=10||!Read(p,2,4))return {Status::Malformed,{}};return {Status::Ok,std::vector<std::uint8_t>(p.begin(),p.end())};}
 if(Read(p,0,2)!=NativeTalentMessage)return {Status::Unsupported,{}};
 if(p.size()<6||Read(p,2,2)!=p.size())return {Status::Malformed,{}};auto id=Read(p,4,2);if((id==309&&p.size()==14)||(id==360&&p.size()==98)||(id==361&&p.size()==22)||(id==77&&p.size()==11&&((p[6]>=66&&p[6]<=70)||(p[6]>=77&&p[6]<=88)||(p[6]>=100&&p[6]<=102)||(p[6]>=106&&p[6]<=108)))){std::vector<std::uint8_t> b(p.begin()+4,p.end());return {Status::Ok,std::move(b)};}
 return {Status::Malformed,{}};
}
}
