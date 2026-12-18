#pragma once
#include <span>
#include <cstdint>
#include <set>
namespace cqyh::ws::wushuang {
inline unsigned Get(std::span<const std::uint8_t> b,unsigned at,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(b[at+i])<<(i*8);return v;}
inline bool Parent(unsigned v){return v>=1&&v<=5;}
inline bool Mingwu(unsigned v){switch(v){case 1001:case 1002:case 1003:case 2001:case 2002:case 2003:case 3001:case 3002:case 3003:case 3004:case 4001:case 4002:case 4003:case 5001:case 5002:case 5003:case 5004:return true;default:return false;}}
inline bool Up(std::span<const std::uint8_t> b){
 if(b.size()<2)return false;const auto op=Get(b,0,2);
 if(op==307||op==309)return b.size()==6&&Parent(Get(b,2,4));
 if(b.size()!=10)return false;const auto a=Get(b,2,4),v=Get(b,6,4);
 switch(op){case 306:return Parent(a)&&v<=1;case 308:return Parent(a)&&(v<=1||v==0xffffffffu);case 310:return Mingwu(a)&&v<=65535;default:return false;}
}
inline bool Skill(std::span<const std::uint8_t> b,std::set<unsigned>& ids,unsigned& active){
 const auto id=Get(b,0,2),level=Get(b,2,2),flag=Get(b,4,2);
 if(!Parent(id)||!ids.insert(id).second||level<1||level>30||flag>1||Get(b,6,4)>100000000)return false;
 active+=flag;if(active>1)return false;std::set<unsigned> seen;
 for(unsigned at=10;at<58;at+=8){const auto m=Get(b,at,2),ml=Get(b,at+2,2),spell=Get(b,at+4,4);
  if(!m){if(ml||spell)return false;continue;}
  if(!Mingwu(m)||m/1000!=id||!seen.insert(m).second||ml!=level||spell>65535)return false;
 }return true;
}
inline bool Down(unsigned target,std::span<const std::uint8_t> b){
 if(b.size()<2||Get(b,0,2)!=target)return false;
 if(target==78)return b.size()==7&&b[2]>=103&&b[2]<=105&&Get(b,3,4)<=3600000;
 if(target==406)return b.size()==6&&Get(b,2,4)<=1000000;
 std::set<unsigned> ids;unsigned active=0;
 if(target==407)return b.size()==60&&Skill(b.subspan(2),ids,active);
 if(target!=408||b.size()<42||Get(b,2,2)!=b.size()||b[4]>2||b[5]>5||b[4]+b[5]>8||Get(b,6,4)>5||b.size()!=42+58*Get(b,6,4))return false;
 for(unsigned at=42;at<b.size();at+=58)if(!Skill(b.subspan(at,58),ids,active))return false;
 std::set<unsigned> placed;for(unsigned i=0;i<8;++i){const auto id=Get(b,10+i*4,4);
  if(i>=unsigned(b[4])+b[5]){if(id!=0xffffffffu)return false;}
  else if(id!=0xffffffffu&&(!ids.count(id)||!placed.insert(id).second))return false;
 }return true;
}
}
