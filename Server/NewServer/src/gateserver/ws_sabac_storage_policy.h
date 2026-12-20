#pragma once
#include <span>
#include <cstdint>
namespace cqyh::ws {
inline bool IsUnavailableSabacStorage(unsigned op,std::span<const std::uint8_t> p){
  switch(op){
  case 164:return p.size()==3 && p[2]==6;
  case 165:return p.size()==8 && p[6]==6 && p[7]<56;
  case 166:return p.size()==8 && p[2]==6 && p[3]<56;
  case 573:return p.size()==6 && p[2]<=6 && p[4]<=6 && (p[2]==6 || p[4]==6) && p[3]<56 && p[5]<56;
  default:return false;
  }
}
}
