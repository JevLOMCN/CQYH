#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
namespace ws::attribute_panel {
enum class RangePatchStatus { Applied,AlreadyInitialized,Rejected };
// Requires caller's image/signature validation and original UI thread. Only
// seven actual DD9100 range rows in group0. No FString or actor writes.
inline RangePatchStatus FillMissingClass6Range(std::span<std::uint8_t> item,int group,int row,int actualClass){
 constexpr std::size_t size=0x1dc;
 constexpr std::array<std::uint32_t,7> low{6,8,10,12,14,2,4},high{7,9,11,13,15,3,5};
 constexpr std::array<std::size_t,6> arrays{0x100,0x120,0x140,0x160,0x180,0x1a0};
 if(item.size()!=size||group!=0||row<0||row>=7||actualClass!=6)return RangePatchStatus::Rejected;
 auto read=[&](std::size_t at){std::uint32_t value;std::memcpy(&value,item.data()+at,4);return value;};
 // Exact range helper flags: name/value/tips/tips-type differ; Int/Int.
 for(auto o:{0x1c0u,0x1c4u,0x1c8u,0x1ccu})if(read(o)!=1)return RangePatchStatus::Rejected;
 if(read(0x1d4)!=0||read(0x1d8)!=0)return RangePatchStatus::Rejected;
 const std::array<std::uint32_t,6> expected{low[row],high[row],low[row],high[row],0x38d1b717u,0x38d1b717u};
 // Actual helper fills all six original classes with identical numeric schema.
 // A changed row/version must reject rather than copying approximate Mage data.
 for(unsigned a=0;a<arrays.size();++a)for(unsigned c=0;c<6;++c)
  if(read(arrays[a]+c*4)!=expected[a])return RangePatchStatus::Rejected;
 bool allZero=true,allExpected=true;
 for(unsigned a=0;a<arrays.size();++a){const auto v=read(arrays[a]+6*4);allZero&=v==0;allExpected&=v==expected[a];}
 if(allExpected)return RangePatchStatus::AlreadyInitialized;
 if(!allZero)return RangePatchStatus::Rejected; // Preserve partial/custom schemas.
 for(unsigned a=0;a<arrays.size();++a)std::memcpy(item.data()+arrays[a]+6*4,&expected[a],4);
 return RangePatchStatus::Applied;
}
}
