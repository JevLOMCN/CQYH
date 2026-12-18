#include "ws_money_protocol.h"
#include <cassert>
#include <cstdint>
#include <iostream>
using namespace cqyh::ws;
using Bytes=std::vector<std::uint8_t>;
void put(Bytes& b,std::size_t o,std::uint64_t v,std::size_t n){for(std::size_t i=0;i<n;++i)b[o+i]=static_cast<std::uint8_t>(v>>(8*i));}
std::uint64_t get(const Bytes& b,std::size_t o,std::size_t n){std::uint64_t v=0;for(std::size_t i=0;i<n;++i)v|=std::uint64_t(b[o+i])<<(8*i);return v;}
int main(){
 Bytes change(30,0);put(change,0,145,2);put(change,6,0x100000001ull,8);
 for(std::size_t i=0;i<4;++i)put(change,14+i*4,0x80000001ull+i,4);
 for(unsigned type=0;type<20;++type){put(change,2,type,4);auto r=EncodeMoneyOutbound(change);assert(r.status==Status::Ok&&r.packets.empty()&&get(r.bytes,0,2)==149);for(std::size_t i=2;i<30;++i)assert(r.bytes[i]==change[i]);}
 for(unsigned type=20;type<22;++type){put(change,2,type,4);assert(EncodeMoneyOutbound(change).status==Status::Unsupported);}
 put(change,2,0,4);put(change,6,1000000000000ull,8);assert(EncodeMoneyOutbound(change).status==Status::Ok);
 put(change,6,1000000000001ull,8);assert(EncodeMoneyOutbound(change).status==Status::Malformed);
 put(change,6,~0ull,8);assert(EncodeMoneyOutbound(change).status==Status::Malformed);
 for(std::size_t n=2;n<30;++n)assert(EncodeMoneyOutbound(std::span(change).first(n)).status==Status::Malformed);
 change.push_back(0);assert(EncodeMoneyOutbound(change).status==Status::Malformed);
 Bytes full(963,0);put(full,0,144,2);
 for(std::size_t t=0;t<20;++t){put(full,2+t*8,0x100000001ull+t,8);put(full,162+t*8,999999999999ull-t,8);}
 put(full,2,0,8);
 for(std::size_t a=0;a<8;++a)for(std::size_t t=0;t<20;++t)put(full,322+a*80+t*4,1000+a*100+t,4);
 // Preserve every configured persisted currency, including high-width values.
 put(full,18,999999999999ull,8);put(full,2+19*8,1000000000000ull,8);put(full,162,123456789012ull,8);put(full,170,987654321098ull,8);
 auto r=EncodeMoneyOutbound(full);assert(r.status==Status::Ok&&r.packets.empty()&&r.bytes.size()==965&&get(r.bytes,0,2)==148&&get(r.bytes,2,2)==965&&r.bytes[4]==0);
 for(std::size_t t=0;t<20;++t){auto& b=r.bytes;const auto row=5+t*48;assert(get(b,row,8)==get(full,2+t*8,8));assert(get(b,row+8,8)==get(full,162+t*8,8));for(std::size_t i=0;i<8;++i)assert(get(b,row+16+i*4,4)==1000+i*100+t);}

 full.back()=1;assert(EncodeMoneyOutbound(full).status==Status::Ok&&EncodeMoneyOutbound(full).bytes[4]==1);full.back()=2;assert(EncodeMoneyOutbound(full).status==Status::Malformed);full.back()=0;
 full.pop_back();assert(EncodeMoneyOutbound(full).status==Status::Malformed);full.push_back(0);full.push_back(0);assert(EncodeMoneyOutbound(full).status==Status::Malformed);
 assert(EncodeMoneyOutbound(Bytes{0,0}).status==Status::Unsupported);assert(EncodeMoneyOutbound(Bytes{144}).status==Status::Malformed);
 Bytes birth(963,0);put(birth,0,144,2);put(birth,2+3*8,10000,8);put(birth,2+1*8,50000000,8);
 auto gift=EncodeMoneyOutbound(birth);assert(gift.status==Status::Ok&&gift.bytes.empty()&&gift.packets.size()==2);
 assert(get(gift.packets[0],0,2)==148&&get(gift.packets[0],5+3*48,8)==10000&&get(gift.packets[0],5+48,8)==50000000);
 assert(gift.packets[1].size()==6&&get(gift.packets[1],0,2)==657&&get(gift.packets[1],2,4)==10000);
 Bytes delta(30,0);put(delta,0,145,2);put(delta,2,3,4);
 for(auto amount:{0ull,10000ull,4294967295ull}){put(delta,6,amount,8);auto d=EncodeMoneyOutbound(delta);assert(d.bytes.empty()&&d.packets.size()==2&&get(d.packets[0],0,2)==149&&get(d.packets[1],2,4)==amount);}
 put(delta,6,4294967296ull,8);auto wide=EncodeMoneyOutbound(delta);assert(wide.packets.empty()&&get(wide.bytes,6,8)==4294967296ull);
 std::cout<<"WS money semantic/width/batch/bounds checks passed\n";
}
