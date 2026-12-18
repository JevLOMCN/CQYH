#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>
namespace cqyh::talent {
struct Curve { int attribute; int values[31]; };
struct Seal { int level,buff,power; };
struct Definition { Curve attributes[2]; Seal seals[3]; };
struct Cost { int experience,injectItem,injectCount,breakItem,breakCount; };
#include "ws_talent_data.inc"
inline constexpr Cost ZhenMoCosts[30]={{0,0,0,0,0},{50,140002,6,0,0},{50,140002,8,0,0},{50,140002,10,0,0},{50,140002,12,0,0},{50,140002,14,0,0},{50,140002,16,0,0},{50,140002,18,0,0},{50,140002,20,0,0},{50,140002,22,140005,60},{150,140002,18,0,0},{150,140002,20,0,0},{150,140002,22,0,0},{150,140002,24,0,0},{150,140002,26,0,0},{150,140002,28,0,0},{150,140002,30,0,0},{150,140002,32,0,0},{150,140002,34,0,0},{150,140002,36,140005,150},{300,140003,5,0,0},{300,140003,6,0,0},{300,140003,8,0,0},{300,140003,10,0,0},{300,140003,12,0,0},{300,140003,14,0,0},{300,140003,16,0,0},{300,140003,18,0,0},{300,140003,20,0,0},{300,140003,22,140005,240}};
inline constexpr Seal ZhenMoSeals[3]={{10,27210,25},{20,27211,30},{30,27212,35}};
struct Slot { int level=0,experience=0,seal=-1; };
enum class Result { Ok,InvalidSlot,InvalidClass,Locked,RoleLevel,AlreadyActive,Full,NeedExperience,NeedMaterial,InvalidSeal,SealLevel };
class State {
 std::array<Slot,7> slots_{};
 static void Put(std::vector<std::uint8_t>& p,std::uint32_t n){for(int i=0;i<4;++i)p.push_back(std::uint8_t(n>>(i*8)));}
 static std::uint32_t Read(const std::uint8_t* p){return std::uint32_t(p[0])|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24;}
 static std::uint32_t Check(const std::uint8_t* p,unsigned n){std::uint32_t h=2166136261u;for(unsigned i=0;i<n;++i)h=(h^p[i])*16777619u;return h;}
public:
 static int RoleLevel(int slot){return slot==6?46:30+slot*5;}
 static const Cost& CostAt(int slot,int level){return slot==6?ZhenMoCosts[level]:Costs[slot][level];}
 static const Seal& SealAt(int cls,int slot,int seal){return slot==6?ZhenMoSeals[seal]:Definitions[cls][slot].seals[seal];}
 static unsigned BlobSize(const std::uint8_t* p,unsigned n){if(!p||n<8||Read(p)!=0x4c545357)return 0;return Read(p+4)==0x00540001&&n>=84?84:Read(p+4)==0x00600002&&n>=96?96:0;}
 int NormalMonsterMaximum(int roleLevel)const{return Ready(6,roleLevel)==Result::Ok?slots_[6].level:0;}
 const Slot& Get(unsigned slot)const{return slots_.at(slot);}
 static bool Valid(int slot){return slot>=0&&slot<7;}
 Result Activate(int quest,int roleLevel){int slot=quest-2041;if(!Valid(slot))return Result::InvalidSlot;if(roleLevel<RoleLevel(slot))return Result::RoleLevel;if(slots_[slot].level)return Result::AlreadyActive;slots_[slot].level=1;return Result::Ok;}
 Result Ready(int slot,int roleLevel)const{if(!Valid(slot))return Result::InvalidSlot;if(!slots_[slot].level)return Result::Locked;if(roleLevel<RoleLevel(slot))return Result::RoleLevel;return Result::Ok;}
 // Consume is a single authoritative inventory operation: false leaves state
 // unchanged. UI prices, counts, current levels and progress are never trusted.
 template<class Consume> Result Inject(int slot,int roleLevel,int roll,Consume consume){
  auto valid=Ready(slot,roleLevel);if(valid!=Result::Ok)return valid;if(roll<0||roll>=10000)return Result::InvalidSlot;
  auto& s=slots_[slot];if(s.level==30)return Result::Full;const auto& c=CostAt(slot,s.level);if(s.experience>=c.experience)return Result::Full;
  if(c.injectItem<=0||c.injectCount<=0||!consume(c.injectItem,c.injectCount))return Result::NeedMaterial;
  int gain=slot==6?(roll<1000?8:roll<9000?4:2):(roll<1000?8:roll<3700?6:roll<7480?4:2);s.experience=(std::min)(c.experience,s.experience+gain);return Result::Ok;
 }
 template<class Consume> Result Upgrade(int slot,int roleLevel,Consume consume){
  auto valid=Ready(slot,roleLevel);if(valid!=Result::Ok)return valid;auto& s=slots_[slot];if(s.level==30)return Result::Full;const auto& c=CostAt(slot,s.level);if(s.experience!=c.experience)return Result::NeedExperience;
  if(c.breakItem>0&&c.breakCount>0&&!consume(c.breakItem,c.breakCount))return Result::NeedMaterial;++s.level;s.experience=0;return Result::Ok;
 }
 Result Select(int slot,int roleLevel,int cls,int seal){auto valid=Ready(slot,roleLevel);if(valid!=Result::Ok)return valid;if(cls<0||cls>=7)return Result::InvalidClass;if(seal<0||seal>=3)return Result::InvalidSeal;if(slots_[slot].level<SealAt(cls,slot,seal).level)return Result::SealLevel;slots_[slot].seal=seal;return Result::Ok;}
 template<class Add> void Attributes(int cls,int roleLevel,Add add)const{if(cls<0||cls>=7)return;for(int i=0;i<6;++i)if(Ready(i,roleLevel)==Result::Ok)for(const auto& curve:Definitions[cls][i].attributes)add(curve.attribute,curve.values[slots_[i].level]);}
 int Power(int cls,int roleLevel)const{if(cls<0||cls>=7)return 0;int n=0;for(int i=0;i<7;++i)if(Ready(i,roleLevel)==Result::Ok){n+=slots_[i].level;if(slots_[i].seal>=0)n+=SealAt(cls,i,slots_[i].seal).power;}return n;}
 std::vector<std::uint8_t> Save()const{std::vector<std::uint8_t> p;Put(p,0x4c545357);Put(p,0x00600002);for(const auto& s:slots_){Put(p,s.level);Put(p,s.experience);Put(p,s.seal<0?0x7fffffffu:std::uint32_t(s.seal));}Put(p,Check(p.data(),unsigned(p.size())));return p;}
 bool Load(const std::uint8_t* p,unsigned n){unsigned size=BlobSize(p,n);if(!size||n!=size||Read(p+size-4)!=Check(p,size-4))return false;State next;const int count=size==84?6:7;for(int i=0;i<count;++i){auto level=Read(p+8+i*12),experience=Read(p+12+i*12),seal=Read(p+16+i*12);if(level>30||seal!=0x7fffffffu&&seal>2)return false;if((!level||level==30)&&experience)return false;if(level>0&&level<30&&experience>unsigned(CostAt(i,level).experience))return false;if(seal!=0x7fffffffu&&level<unsigned(SealAt(0,i,seal).level))return false;next.slots_[i]={int(level),int(experience),seal==0x7fffffffu?-1:int(seal)};}*this=next;return true;}

 std::vector<std::uint8_t> Snapshot(std::uint32_t role)const{std::vector<std::uint8_t> p{0x68,1};Put(p,role);Put(p,0x67980000u);for(const auto& s:slots_){Put(p,s.level);Put(p,s.experience);Put(p,s.seal<0?0x7fffffffu:std::uint32_t(s.seal));}return p;}
 std::vector<std::uint8_t> Acknowledge(int slot)const{if(!Valid(slot))return {};std::vector<std::uint8_t> p{0x69,1};Put(p,slot);Put(p,slots_[slot].level);Put(p,slots_[slot].experience);Put(p,slots_[slot].seal<0?0x7fffffffu:std::uint32_t(slots_[slot].seal));return p;}
};
}
