#include "ws_drop_protocol.h"
#include <cassert>
#include <iostream>
using namespace cqyh::ws;using Bytes=std::vector<std::uint8_t>;
void put(Bytes& p,std::size_t o,std::uint32_t v,std::size_t n){for(std::size_t i=0;i<n;++i)p[o+i]=static_cast<std::uint8_t>(v>>(i*8));}
std::uint32_t get(const Bytes& p,std::size_t o,std::size_t n){std::uint32_t v=0;for(std::size_t i=0;i<n;++i)v|=std::uint32_t(p[o+i])<<(i*8);return v;}
void row(Bytes& p,std::size_t o,std::uint32_t id){put(p,o,id,4);put(p,o+4,12345,2);put(p,o+6,54321,2);put(p,o+8,777,2);put(p,o+10,90183,4);put(p,o+14,1,4);}
int main(){
 Bytes spawn(24,0);put(spawn,0,146,2);put(spawn,2,0x3000027b,4);row(spawn,6,0x50001234);
 auto r=EncodeDropOutbound(spawn,{});assert(r.status==Status::Ok&&r.bytes.size()==30&&get(r.bytes,0,2)==150&&get(r.bytes,2,2)==30&&get(r.bytes,26,4)==0);
 for(std::size_t i=2;i<spawn.size();++i)assert(spawn[i]==r.bytes[i+2]);
 for(std::size_t n=2;n<24;++n)assert(EncodeDropOutbound(std::span(spawn).first(n),{}).status==Status::Malformed);
 put(spawn,20,0,4);assert(EncodeDropOutbound(spawn,{}).status==Status::Malformed);
 for(std::size_t count:{std::size_t(0),std::size_t(1),std::size_t(300),std::size_t(3640)}){
  Bytes list(9+count*18,0);put(list,0,147,2);put(list,2,static_cast<std::uint32_t>(list.size()),2);list[4]=1;put(list,5,static_cast<std::uint32_t>(count),4);
  for(std::size_t i=0;i<count;++i)row(list,9+i*18,0x50000001+static_cast<std::uint32_t>(i));
  r=EncodeDropOutbound(list,{});assert(r.status==Status::Ok);
  auto packets=r.packets;if(!r.bytes.empty())packets.push_back(r.bytes);std::size_t seen=0;
  for(auto& b:packets){assert(get(b,0,2)==151&&get(b,2,2)==b.size()&&b.size()<=65535&&b[4]==1);auto n=get(b,5,4);assert(b.size()==9+n*22);
   for(std::size_t i=0;i<n;++i){for(std::size_t j=0;j<18;++j)assert(b[9+i*22+j]==list[9+(seen+i)*18+j]);assert(get(b,9+i*22+18,4)==1);}seen+=n;}
  assert(seen==count);if(count==3640)assert(r.bytes.empty()&&packets.size()==2);
  put(list,5,static_cast<std::uint32_t>(count+1),4);assert(EncodeDropOutbound(list,{}).status==Status::Malformed);
 }
 Bytes pickup{48,0,0x34,0x12,0,0x50,2};r=DecodeDropInbound(pickup);assert(r.status==Status::Ok&&get(r.bytes,0,2)==47);for(std::size_t i=2;i<7;++i)assert(r.bytes[i]==pickup[i]);pickup.pop_back();assert(DecodeDropInbound(pickup).status==Status::Malformed);
 Bytes notice(12,0);put(notice,0,132,2);put(notice,2,12,2);put(notice,4,123,4);
 DropSettings settings{[](std::span<const std::uint8_t> p,std::size_t& used){used=p.size();Bytes record(38,0);record[0]=15;return Result{Status::Ok,std::move(record)};}};
 r=EncodeDropOutbound(notice,settings);assert(r.status==Status::Ok&&get(r.bytes,0,2)==135&&r.bytes.size()==46&&get(r.bytes,4,4)==123&&r.bytes[8]==15);
 settings.encodeItemRecord=[](std::span<const std::uint8_t>,std::size_t& used){used=0;return Result{Status::Ok,Bytes(38,15)};};assert(EncodeDropOutbound(notice,settings).status==Status::Malformed);
 Bytes money(10,0);put(money,0,133,2);put(money,2,19,4);put(money,6,77,4);r=EncodeDropOutbound(money,{});assert(r.status==Status::Ok&&get(r.bytes,0,2)==136&&get(r.bytes,2,4)==19&&get(r.bytes,6,4)==77);
 put(money,2,20,4);assert(EncodeDropOutbound(money,{}).status==Status::Malformed);
 assert(EncodeDropOutbound(Bytes{148,0},{}).status==Status::Unsupported);
 std::cout<<"WS drop150/list151/pickup48/item135/money136 widths/ownership-hint/batch/bounds passed\n";
}
