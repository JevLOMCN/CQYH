#include <Windows.h>
#pragma warning(push)
#pragma warning(disable:4100 4201)
#include "std_type.h"
#include "t2c_message.h"
#include "c2g_message.h"
#include "g2c_message.h"
#pragma warning(pop)
#include <cstring>
#include <algorithm>
#include "ws_role_detail_protocol.h"
namespace cqyh::ws {
namespace {
using Bytes=std::vector<std::uint8_t>;
unsigned U16(std::span<const std::uint8_t> p,std::size_t o=0){return p[o]|unsigned(p[o+1])<<8;}
void Put16(Bytes& b,std::size_t o,unsigned v){b[o]=static_cast<std::uint8_t>(v);b[o+1]=static_cast<std::uint8_t>(v>>8);}
bool Shared(unsigned id){return(id>=2&&id<=26)||(id>=29&&id<=31)||(id>=34&&id<=38)||id==45||(id>=50&&id<=52);}
Result Bad(){return{Status::Malformed,{}};}
Result No(){return{Status::Unsupported,{}};}
}
Result DecodeRoleDetailInbound(std::span<const std::uint8_t> p){
 if(p.size()<2)return Bad();if(U16(p)!=20)return No();if(p.size()!=22)return Bad();
 if(!(p[2]|p[3]|p[4]|p[5]))return Bad();
 // Both actual producers carry role ID and four genuine cache CRCs,22B.
 Bytes b(p.begin(),p.end());std::fill(b.begin()+6,b.end(),0);return{Status::Ok,std::move(b)};
}
Result EncodeRoleDetailOutbound(std::span<const std::uint8_t> p){
 static_assert(sizeof(ExternalMessage::ATTR_DATA)==7);
 static_assert(sizeof(ExternalMessage::G2C_SYNC_ROLE_ATTR_DATA)==12);
 if(p.size()<2)return Bad();if(U16(p)!=34)return No();
 if(p.size()<12||p.size()>65535||U16(p,2)!=p.size()||(p.size()-sizeof(ExternalMessage::G2C_SYNC_ROLE_ATTR_DATA))%sizeof(ExternalMessage::ATTR_DATA))return Bad();
 if(!(p[4]|p[5]|p[6]|p[7]))return Bad();
 Bytes b(p.begin(),p.begin()+12);bool seen[256]{};
 for(std::size_t o=sizeof(ExternalMessage::G2C_SYNC_ROLE_ATTR_DATA);o<p.size();o+=sizeof(ExternalMessage::ATTR_DATA)){
  ExternalMessage::ATTR_DATA attr{};std::memcpy(&attr,p.data()+o,sizeof(attr));
  const auto id=attr.byAttrID;if(seen[id])return Bad();seen[id]=true;
  if(!Shared(id))continue;b.push_back(0);b.push_back(0);b.push_back(id);const auto value=static_cast<std::uint32_t>(attr.nAttrValue);
  for(unsigned n=0;n<4;++n)b.push_back(static_cast<std::uint8_t>(value>>(n*8)));
 }
 // Actual Shipping140E62850 reads ID@record+2/value@record+3.
 // Shipping computes count from(size-12)/7; +8 is native fatigue, not count.
 Put16(b,2,static_cast<unsigned>(b.size()));return{Status::Ok,std::move(b)};
}
}
