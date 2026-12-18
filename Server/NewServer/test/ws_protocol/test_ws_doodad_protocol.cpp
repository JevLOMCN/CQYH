#include "ws_doodad_protocol.h"
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
using Bytes=std::vector<std::uint8_t>;
void put(Bytes& p,std::size_t n,std::uint16_t v){p[n]=static_cast<std::uint8_t>(v);p[n+1]=static_cast<std::uint8_t>(v>>8);}
unsigned word(const Bytes& p){return p[0]+(unsigned(p[1])<<8);}
int main(){
 for(auto pair: {std::pair{70,11},std::pair{148,19},std::pair{150,12},std::pair{151,11}}){
  Bytes p(pair.second,0xa5);put(p,0,static_cast<std::uint16_t>(pair.first));if(pair.first==151)p[10]=1;
  auto r=EncodeDoodadOutbound(p);assert(r.status==Status::Ok&&word(r.bytes)==unsigned(pair.first==70?70:pair.first+4));
  assert(r.packets.empty());for(std::size_t i=2;i<p.size();++i)assert(p[i]==r.bytes[i]);
  for(std::size_t n=2;n<p.size();++n)assert(EncodeDoodadOutbound(std::span(p).first(n)).status==Status::Malformed);
  p.push_back(0);assert(EncodeDoodadOutbound(p).status==Status::Malformed);
 }
 for(std::size_t rows: {std::size_t(0),std::size_t(1),std::size_t(32),std::size_t(3854)}){
  Bytes p(4+17*rows,0);put(p,0,149);put(p,2,static_cast<std::uint16_t>(p.size()));
  for(std::size_t i=4;i<p.size();++i)p[i]=static_cast<std::uint8_t>(i);
  auto r=EncodeDoodadOutbound(p);assert(r.status==Status::Ok&&word(r.bytes)==153&&r.bytes.size()==p.size());
  for(std::size_t i=2;i<p.size();++i)assert(p[i]==r.bytes[i]);
  p.push_back(0);put(p,2,static_cast<std::uint16_t>(p.size()));assert(EncodeDoodadOutbound(p).status==Status::Malformed);
 }
 Bytes leaves{63,0,12,0,0x11,0,0,0x30,0x22,0,0,0x30};
 auto leaving=EncodeDoodadOutbound(leaves);assert(leaving.status==Status::Ok&&leaving.bytes==leaves);
 leaves.push_back(0);put(leaves,2,13);assert(EncodeDoodadOutbound(leaves).status==Status::Malformed);
 Bytes bad(65536,0);put(bad,0,149);assert(EncodeDoodadOutbound(bad).status==Status::Malformed);
 Bytes corrupt(21,0);put(corrupt,0,149);put(corrupt,2,20);assert(EncodeDoodadOutbound(corrupt).status==Status::Malformed);
 Bytes stop(11,0);put(stop,0,151);stop[10]=2;assert(EncodeDoodadOutbound(stop).status==Status::Malformed);
 Bytes open{116,0,0x78,0x56,0x34,0x30};auto r=DecodeDoodadInbound(open);assert(r.status==Status::Ok&&word(r.bytes)==78);
 for(std::size_t i=2;i<6;++i)assert(r.bytes[i]==open[i]);
 open.pop_back();assert(DecodeDoodadInbound(open).status==Status::Malformed);
 assert(DecodeDoodadInbound(Bytes{117,0}).status==Status::Unsupported);
 assert(EncodeDoodadOutbound(Bytes{144,0}).status==Status::Unsupported);
 std::cout<<"WS doodad appear/list/begin/end/open/count/bounds checks passed\n";
}
