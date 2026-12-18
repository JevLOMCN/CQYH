#pragma once
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>
namespace owned_drop_packet {
using Bytes=std::span<const unsigned char>;
inline unsigned U16(Bytes b,size_t at){return unsigned(b[at])|(unsigned(b[at+1])<<8);}
inline unsigned U32(Bytes b,size_t at){unsigned x{};std::memcpy(&x,b.data()+at,4);return x;}
inline bool Valid(Bytes b){
 if(b.size()<30||b.size()>59763||U16(b,0)!=150||U16(b,2)!=b.size())return false;
 const auto owners=U32(b,26);
 if(owners>(b.size()-30)/4||b.size()!=30+size_t(owners)*4||
    (U32(b,8)>>28)!=5||U32(b,18)>0x7fffffffu||!U32(b,22)||U32(b,22)>0x7fffffffu)return false;
 for(size_t i=0;i<owners;++i){const auto owner=U32(b,30+i*4);if(!owner||owner>=0x10000000u)return false;}
 return true;
}
inline bool Native(Bytes b,std::vector<unsigned char>& out){
 out.clear();if(!Valid(b))return false;out.assign(b.size()+8,0);
 out[0]=152;out[2]=static_cast<unsigned char>(out.size());out[3]=static_cast<unsigned char>(out.size()>>8);
 // CD5FF0 is the verified post-decode body consumer. Its 8-byte native
 // network-cipher header is unused here; signed12 authenticates the carrier.
 std::memcpy(out.data()+12,b.data()+4,b.size()-4);return true;
}
}
