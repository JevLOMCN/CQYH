#pragma once
#include "ws_protocol.h"
#include <array>
#include <algorithm>
namespace cqyh::ws { namespace dragon_codec {
inline constexpr unsigned Carrier=509;
inline unsigned Read(std::span<const std::uint8_t> p,unsigned at,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(p[at+i])<<(8*i);return v;}
inline void Put(std::vector<std::uint8_t>& p,unsigned at,unsigned n,unsigned bytes){for(unsigned i=0;i<bytes;++i)p[at+i]=std::uint8_t(n>>(8*i));}
inline bool Part(unsigned part){for(unsigned n:std::array<unsigned,8>{0,1,3,6,7,8,9,10})if(n==part)return true;return false;}
inline Result Inbound(std::span<const std::uint8_t> p){
 if(p.size()<2)return {Status::Malformed,{}};if(Read(p,0,2)!=910)return {Status::Unsupported,{}};
 if(p.size()<6||Read(p,2,2)!=p.size())return {Status::Malformed,{}};p=p.subspan(4);const unsigned id=Read(p,0,2);unsigned expected=0;
 // Verified current Shipping producers cf6910/cf6960/cf69b0/cf69e0,
 // cf6a10/cf6a40/cf6a70. These are +2 from the C# reference opcodes.
 switch(id){case 228:expected=3;break;case 229:expected=4;break;case 222:expected=10;break;case 223:expected=11;break;case 224:case 225:case 241:expected=4;break;case 226:expected=6;break;case 227:expected=2;break;case 235:expected=19;break;default:return {Status::Unsupported,{}};}
 if(p.size()!=expected)return {Status::Malformed,{}};
 if((id==228&&p[2]>1)||(id==229&&!Read(p,2,2)))return {Status::Malformed,{}};
 if((id==222||id==223||id==224||id==225)&&!Part(p[2]))return {Status::Malformed,{}};
 if(id==222&&(p[3]<1||p[3]>3))return {Status::Malformed,{}};
 if(id==223&&(p[3]<1||p[3]>3||(p[3]==2&&p[4]!=0&&p[4]!=4)||(p[3]==3&&p[4]>5)))return {Status::Malformed,{}};
 if((id==224||id==225)&&p[3]>=6)return {Status::Malformed,{}};
 if(id==241&&(p[2]>1||p[3]>=6))return {Status::Malformed,{}};
 if(id==235&&p[2]>=6)return {Status::Malformed,{}};
 // Shipping leaves trailing six bytes uninitialized in222/223. They carry
 // no business fields and must neither become a cost nor a client seed.
 const unsigned body=id==222?4:id==223?5:expected;
 std::vector<std::uint8_t> b(body+4);Put(b,0,Carrier,2);Put(b,2,unsigned(b.size()),2);std::copy(p.begin(),p.begin()+body,b.begin()+4);return {Status::Ok,std::move(b)};
 }
inline bool ValidPart(std::span<const std::uint8_t> p,unsigned at){
 if(at+97>p.size()||!Part(p[at]))return false;
 for(unsigned s=0;s<6;++s){if(Read(p,at+1+s*4,4)>1)return false;const auto width=Read(p,at+25+s*12,4),id=Read(p,at+29+s*12,4);if(width>2||(id==0&&Read(p,at+33+s*12,4)!=0)||(id!=0&&width==0))return false;}return true;
}
inline Result Outbound(std::span<const std::uint8_t> p){
 if(p.size()<2)return {Status::Malformed,{}};if(Read(p,0,2)!=Carrier)return {Status::Unsupported,{}};
 if(p.size()<6||Read(p,2,2)!=p.size())return {Status::Malformed,{}};auto b=p.subspan(4);const auto id=Read(b,0,2);bool valid=false;
 if(id==76&&b.size()==54&&Read(b,38,4)<=1170000000u&&std::all_of(b.begin()+42,b.end(),[](auto c){return c==0;}))valid=true;
 else if(id==326&&b.size()>=136&&Read(b,2,2)==b.size()&&b[4]<=1&&b[5]==8&&b[6]<=48&&b[7]>=4&&b[7]<=6&&b.size()==136+8*97+b[6]*50){
  valid=true;std::array<bool,13> seen{};for(unsigned i=0;i<8;++i){unsigned at=136+i*97;if(!ValidPart(b,at)||seen[b[at]]){valid=false;break;}seen[b[at]]=true;}
  if(valid)for(unsigned at=136+8*97;at<b.size();at+=50)if(b[at]>=b[7]||!Part(b[at+1])){valid=false;break;}
 }else if(id==327&&b.size()==100&&b[2]<=5)valid=ValidPart(b,3);
 else if(id==328&&b.size()==27&&Part(b[2])){valid=true;for(unsigned i=0;i<6;++i)if(Read(b,3+i*4,4)>1)valid=false;}
 else if(id==329&&b.size()==52)valid=b[2]<6&&Part(b[3]);
 else if(id==330&&b.size()==7)valid=Read(b,2,4)>0;
 // Current421 is a separate native six-skill display model, not CHAR_ATTR.
 else if(id==421&&b.size()==34){valid=Read(b,26,4)==0&&Read(b,30,4)==0;for(unsigned n=0;n<6;++n)if(Read(b,2+n*4,4)>0x7fffffffu)valid=false;}
 else if(id==332&&b.size()==6)valid=Read(b,2,4)>=4&&Read(b,2,4)<=6;
 else if(id==9&&b.size()==14)valid=Read(b,2,4)==1714&&Read(b,6,4)<=8000000&&Read(b,10,4)==0;
 else if(id==401&&b.size()==19)valid=b[2]<6&&std::find(b.begin()+3,b.end(),std::uint8_t(0))!=b.end();
 else if(id==345&&b.size()>=6&&Read(b,2,2)==b.size()){const unsigned count=Read(b,4,2);valid=count>0&&count<=8&&b.size()==6+count*97;std::array<bool,13> seen{};if(valid)for(unsigned i=0;i<count;++i){const unsigned at=6+i*97;if(!ValidPart(b,at)||seen[b[at]]){valid=false;break;}seen[b[at]]=true;}}

 // Preserve the private carrier until the owned bridge. Its current Shipping
 // payload must bypass the legacy opcode translator exactly once.
 if(!valid)return {Status::Malformed,{}};return {Status::Ok,std::vector<std::uint8_t>(p.begin(),p.end())};
}
}}
