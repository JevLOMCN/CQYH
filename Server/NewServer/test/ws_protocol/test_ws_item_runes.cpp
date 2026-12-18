#include <Windows.h>
#include "std_type.h"
#include "g2c_message.h"
#include "ws_protocol.h"
#include <array>
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
using B=std::vector<std::uint8_t>;
static void put(B& b,std::size_t o,std::uint32_t v,unsigned n){for(unsigned i=0;i<n;++i)b[o+i]=static_cast<std::uint8_t>(v>>(8*i));}
static std::uint32_t get(const B& b,std::size_t o,unsigned n){std::uint32_t v=0;for(unsigned i=0;i<n;++i)v|=std::uint32_t(b.at(o+i))<<(8*i);return v;}
static void add(B& b,std::uint32_t v,unsigned n){auto at=b.size();b.resize(at+n);put(b,at,v,n);}
static B record(std::uint32_t bits){
 B b(28);b[0]=3;put(b,1,0x76543210,4);put(b,9,99900199,4);b[13]=1;b[14]=7;put(b,15,12345,4);put(b,19,67890,4);put(b,24,bits,4);
 if(bits&1)add(b,1,1);
 for(unsigned i=0;i<4;++i)if(bits&(2u<<i))add(b,100+i,2);
 for(unsigned i=0;i<6;++i)if(bits&(0x20u<<i))add(b,32001+i,2);
 if(bits&0x800)add(b,9,1);
 if(bits&0x1000)for(auto v:{3,4,5,6,0,0})add(b,v,1);
 if(bits&0x2000)add(b,0x11223344,4);
 for(unsigned i=0;i<3;++i)if(bits&(0x4000u<<i))add(b,1000+i,4);
 if(bits&0x40000)add(b,0xfedcba98,4);
 return b;
}
static B change(const B& r){B b(4);put(b,0,ExternalMessage::g2c_item_change,2);b.insert(b.end(),r.begin(),r.end());put(b,2,static_cast<std::uint32_t>(b.size()),2);return b;}
int main(){
 LoginAckSettings cfg;cfg.isEquipmentTemplate=[](std::uint32_t id){return id==99900199;};unsigned checks=0;
 auto check=[&](bool value){assert(value);++checks;};
 // Native optional order is the actual ItemInfo::Save order, not WS order.
 for(auto bits:{0u,0x20u,0x400u,0x7e0u,0x40000u,0x407e0u,0x5ffffu}){
  auto native=record(bits);auto r=EncodeOutbound(change(native),"owned-test",cfg);
  check(r.status==Status::Ok);const auto& w=r.bytes;check(get(w,0,2)==128&&get(w,2,2)==w.size());
  const std::size_t base=4;check(w[base]==15&&get(w,base+1,4)==0x76543210&&get(w,base+9,4)==99900199);
  check(w[base+13]==1&&w[base+14]==7&&get(w,base+15,4)==12345&&get(w,base+19,4)==67890);
  check(get(w,base+24,2)==0x100);const auto wb=get(w,base+26,4);check((wb&0x7e0)==0);
  std::size_t at=base+34;
  if(wb&1){check(w[at]==((bits&1)?1:0));++at;}
  for(unsigned i=0;i<4;++i)if(bits&(2u<<i)){check(get(w,at,2)==100+i);at+=2;}
  check(get(w,at,2)==((bits>>5)&63));at+=2;
  check(get(w,at,4)==((bits&0x40000)?0xfedcba98u:0));at+=4;
  for(unsigned i=0;i<6;++i)if(bits&(0x20u<<i)){check(get(w,at,2)==32001+i);at+=2;}
  if(bits&0x800){check(w[at++]==9);}
  if(bits&0x1000){check(w[at]==3&&w[at+1]==0&&w[at+2]==4&&w[at+3]==5&&w[at+4]==6);for(unsigned i=5;i<11;++i)check(w[at+i]==0);at+=11;}
  if(bits&0x2000){check(get(w,at,4)==0x11223344);at+=4;}
  for(unsigned i=0;i<3;++i)if(bits&(0x4000u<<i)){check(get(w,at,4)==1000+i);at+=4;}
  check((wb&0x80000)!=0&&get(w,at,4)==0);at+=4;check(at==w.size());
  // Every partial optional field is rejected, rather than shifting later IDs.
  for(std::size_t n=28;n<native.size();++n){B truncated(native.begin(),native.begin()+n);check(EncodeOutbound(change(truncated),"owned-test",cfg).status==Status::Malformed);}
  auto extra=native;extra.push_back(0);check(EncodeOutbound(change(extra),"owned-test",cfg).status==Status::Malformed);
 }
 for(auto bits:{0x20000u,0x80000u})check(EncodeOutbound(change(record(bits)),"owned-test",cfg).status==Status::Unsupported);
 std::cout<<checks<<" ItemRecord rune/wash/order/truncation checks passed\n";
}
