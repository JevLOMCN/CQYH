#include <Windows.h>
#include "std_type.h"
#include "m2c_message.h"
#include "g2c_message.h"
#include "ws_commerce_message.h"
#include "ws_commerce_protocol.h"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace cqyh::ws;
using namespace ExternalMessage;
using B=std::vector<std::uint8_t>;
void put(B& b,size_t at,unsigned v,unsigned n){for(unsigned i=0;i<n;++i)b.at(at+i)=std::uint8_t(v>>(8*i));}
unsigned get(const B& b,size_t at,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(b.at(at+i))<<(8*i);return v;}
template<class T>B packet(unsigned id){B b(sizeof(T));put(b,0,id,2);return b;}
int main(){
 auto r=DecodeCommerceInbound(B{103,0});assert(r.status==Status::Ok);assert(DecodeCommerceInbound(B{103,0,0}).status==Status::Malformed);
 B buy(42);put(buy,0,600,2);put(buy,2,21001,4);put(buy,6,2,4);r=DecodeCommerceInbound(buy);assert(r.status==Status::Ok);assert(get(r.bytes,2,4)==21001&&get(r.bytes,6,4)==2);put(buy,6,0,4);assert(DecodeCommerceInbound(buy).status==Status::Malformed);put(buy,6,1001,4);assert(DecodeCommerceInbound(buy).status==Status::Malformed);
 B gmm(10);put(gmm,0,620,2);put(gmm,2,1234,4);r=DecodeCommerceInbound(gmm);assert(r.status==Status::Ok&&r.bytes.size()==14&&get(r.bytes,0,2)==850&&get(r.bytes,4,2)==620&&get(r.bytes,6,4)==1234);
 B mail(14);put(mail,0,551,2);put(mail,6,987,4);r=DecodeCommerceInbound(mail);assert(r.status==Status::Ok&&r.bytes.size()==6&&get(r.bytes,2,4)==987);mail.resize(13);assert(DecodeCommerceInbound(mail).status==Status::Malformed);
 CommerceSettings s;s.encodeItemRecord=[](std::span<const std::uint8_t> p,size_t& used){if(p.size()<3)return Result{Status::Malformed,{}};used=3;return Result{Status::Ok,{7,8,9,10}};};
 B cat(sizeof(M2C_SYNC_REAL_MONEY_SHOP_DATA)+sizeof(REAL_MONEY_ITEM_INFO));put(cat,0,m2c_sync_real_money_shop_data,2);put(cat,2,unsigned(cat.size()),2);put(cat,8,1,4);size_t at=sizeof(M2C_SYNC_REAL_MONEY_SHOP_DATA);put(cat,at,21004,4);put(cat,at+4,3,2);cat[at+6]=2;cat[at+7]=1;put(cat,at+8,150,4);put(cat,at+12,200,4);put(cat,at+16,5,4);
 r=EncodeCommerceOutbound(cat,s);assert(r.status==Status::Ok&&r.bytes.size()==79&&get(r.bytes,0,2)==658&&get(r.bytes,8,4)==1);assert(get(r.bytes,12,4)==21004&&get(r.bytes,16,4)==3&&get(r.bytes,23,4)==200&&get(r.bytes,27,4)==150&&r.bytes[43]==5);cat.pop_back();assert(EncodeCommerceOutbound(cat,s).status==Status::Malformed);
 B list(8+36+3);put(list,0,850,2);put(list,2,unsigned(list.size()),2);put(list,4,677,2);list[6]=2;list[7]=1;put(list,8,1234,4);r=EncodeCommerceOutbound(list,s);assert(r.status==Status::Ok&&r.bytes.size()==46&&get(r.bytes,0,2)==677&&get(r.bytes,6,4)==1234&&r.bytes.back()==10);list.push_back(0);put(list,2,unsigned(list.size()),2);assert(EncodeCommerceOutbound(list,s).status==Status::Malformed);
 auto detail=packet<M2C_MAIL_READ>(m2c_mail_read);r=EncodeCommerceOutbound(detail,s);assert(r.status==Status::Ok&&r.bytes.size()==674&&get(r.bytes,0,2)==576);
 B claim(6);put(claim,0,m2c_mail_get_attach_success,2);put(claim,2,987,4);r=EncodeCommerceOutbound(claim,s);assert(r.status==Status::Ok&&r.bytes.size()==14&&get(r.bytes,6,4)==987);
 std::cout<<"PASS commerce protocol: strict lengths, quantities, GMM envelope/item conversion, 67-byte catalogue prices, mail layouts\n";
}
