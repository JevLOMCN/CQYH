#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
namespace privilege_expiry {
constexpr unsigned Opcode=752;
using Body=std::array<unsigned char,24>;
inline unsigned U32(std::span<const unsigned char> b,size_t at){unsigned x{};std::memcpy(&x,b.data()+at,4);return x;}
inline void Put(Body& b,size_t at,unsigned x){std::memcpy(b.data()+at,&x,4);}
struct View {unsigned role{},now{},type{},start{},expire{},previousExpire{};};
inline bool Parse(std::span<const unsigned char> b,View& v){
 v={};if(b.size()!=24)return false;
 View n{U32(b,0),U32(b,4),b[8],U32(b,12),U32(b,16),U32(b,20)};
 if(!n.role||n.role>=0x10000000u||!n.now||n.now>0x7fffffffu||b[9]||b[10]||b[11]||
    (n.type!=0&&n.type!=7)||n.start>0x7fffffffu||n.expire>0x7fffffffu||n.previousExpire>0x7fffffffu)return false;
 if(n.type==0?(n.start||n.expire):(!n.start||n.start>n.now||n.expire<=n.now||n.expire<=n.start))return false;
 v=n;return true;
}
inline Body Encode(unsigned role,unsigned now,unsigned type,unsigned start,unsigned expire,unsigned previousExpire){
 Body b{};Put(b,0,role);Put(b,4,now);b[8]=static_cast<unsigned char>(type);Put(b,12,start);Put(b,16,expire);Put(b,20,previousExpire);return b;
}
}
