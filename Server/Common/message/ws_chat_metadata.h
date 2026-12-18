#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
namespace cqyh::ws_chat {
// M2C_CHAT_MESSAGE has a 4-byte bitfield allocation at12. Bytes13..15
// are not bitfield members. Internal tagged level metadata changes neither
// native size nor text offset; native consumers ignore these bytes.
inline void SetLevel(unsigned char* p,std::size_t size,unsigned level){
 if(size<16||level>255)return;p[13]=static_cast<unsigned char>(level);p[14]=0x57;p[15]=0x53;
}
inline std::optional<std::int32_t> Level(const unsigned char* p,std::size_t size){
 if(size<16||p[14]!=0x57||p[15]!=0x53)return std::nullopt;return p[13];
}

// Friend chat has no unused header bytes. Its original header and NUL-terminated
// message stay intact; this tagged internal suffix carries the actual MS level.
inline constexpr std::size_t FriendTagSize=8;
inline bool SetFriendLevel(unsigned char* p,std::size_t size,unsigned level){
 if(!p||size<9+2+FriendTagSize||level>255||p[size-FriendTagSize-1]!=0)return false;
 const auto at=size-FriendTagSize;p[at]=0x57;p[at+1]=0x53;p[at+2]=0x46;p[at+3]=0x31;
 for(unsigned i=0;i<4;++i)p[at+4+i]=static_cast<unsigned char>(level>>(i*8));return true;
}
inline std::optional<std::int32_t> FriendLevel(const unsigned char* p,std::size_t size){
 if(!p||size<9+2+FriendTagSize||p[size-FriendTagSize-1]!=0)return std::nullopt;
 const auto at=size-FriendTagSize;if(p[at]!=0x57||p[at+1]!=0x53||p[at+2]!=0x46||p[at+3]!=0x31)return std::nullopt;
 unsigned level=0;for(unsigned i=0;i<4;++i)level|=static_cast<unsigned>(p[at+4+i])<<(i*8);
 return level<=255?std::optional<std::int32_t>(static_cast<std::int32_t>(level)):std::nullopt;
}
}
