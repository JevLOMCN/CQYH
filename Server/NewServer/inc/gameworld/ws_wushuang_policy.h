#pragma once
#include "ws_wushuang_data.generated.h"
#include <array>
#include <algorithm>
#include <cstdint>
#include <vector>

namespace cqyh::wushuang {
const data::Params* Parameters(int spell,int level);
// Explicit user-approved reconstruction, configurable at normal server startup.
// Client grade prices, probabilities and per-level effects remain independent.
struct Rules {
 int enabled=1,baseMaximum=50,initial=50,recoveryAmount=1,recoveryMs=5000;
 int breakthroughMaximum=5,allMingwuOnLearn=1,mingwuFollowParent=1;
 bool Valid()const{return enabled>=0&&enabled<=1&&baseMaximum>0&&baseMaximum<=1000000&&initial>=0&&initial<=baseMaximum&&recoveryAmount>=0&&recoveryAmount<=1000000&&recoveryMs>=1000&&recoveryMs<=3600000&&breakthroughMaximum==5&&allMingwuOnLearn==1&&mingwuFollowParent==1;}
};
struct Progress {std::uint16_t level=0;std::uint32_t experience=0,cooldownUntil=0;};
struct Binding {std::uint16_t mingwu=0;std::int32_t spell=0;};
struct State {
 bool initialized=false;
 std::int32_t wp=0;
 std::uint32_t recoveryRemainder=0;
 std::uint8_t active=0;
 std::array<Progress,5> skills{};
 std::array<std::int32_t,8> equipped{};
 std::array<Binding,17> bindings{};
 State(){equipped.fill(-1);int n=0;for(const auto& x:data::Skills)for(int id:x.mingwu)if(id)bindings[n++].mingwu=std::uint16_t(id);}
 const Progress* Get(int id)const{return id>=1&&id<=5?&skills[id-1]:nullptr;}
 Progress* Get(int id){return id>=1&&id<=5?&skills[id-1]:nullptr;}
 int MingwuLevel(int id)const{for(const auto& x:data::Skills)for(int m:x.mingwu)if(id==m)return skills[x.id-1].level;return 0;}
 int ActiveMingwuLevel(int id)const{return active==id/1000?MingwuLevel(id):0;}
 int BoundSpell(int id)const{for(const auto& b:bindings)if(b.mingwu==id)return b.spell;return 0;}
 bool SetBinding(int id,int spell,int cls){
  const auto* row=data::FindMingwu(id,cls);if(!row||row->passive||!MingwuLevel(id))return false;
  if(spell){bool legal=false;for(int value:row->support)if(value&&value==spell)legal=true;if(!legal)return false;}
  for(const auto& b:bindings)if(b.mingwu!=id&&spell&&b.spell==spell)return false;
  for(auto& b:bindings)if(b.mingwu==id){b.spell=spell;return true;}return false;
 }
 int Maximum(const Rules& rules,int cls)const{
  if(!initialized)return 0;int value=rules.baseMaximum;
  for(const auto& s:skills)value+=int(s.level/10)*rules.breakthroughMaximum;
  for(int id:{3004,5004})if(const int level=ActiveMingwuLevel(id)){
   const auto* m=data::FindMingwu(id,cls);const auto* p=m?Parameters(m->spell,level):nullptr;
   if(p)value+=p->x[0];
  }
  return (std::max)(0,value);
 }
 bool Valid(const Rules& rules,int cls)const{
  if(!rules.Valid()||cls<0||cls>6||active>5||wp<0||recoveryRemainder>=unsigned(rules.recoveryMs))return false;
  if(active&&!skills[active-1].level)return false;
  for(unsigned i=0;i<8;++i){const int id=equipped[i];if(id==-1)continue;
   if(i>=2||id<1||id>5||!skills[id-1].level)return false;
   if(i==1&&equipped[0]==id)return false;
  }
  for(int i=0;i<5;++i){const auto& p=skills[i];if(p.level>30)return false;if(!p.level&&(p.experience||p.cooldownUntil))return false;if(p.level){const auto* g=data::FindGrade(i+1,p.level);if(!g||p.experience>unsigned(g->experience))return false;}}
  for(const auto& b:bindings)if(b.spell){const auto* m=data::FindMingwu(b.mingwu,cls);if(!m||m->passive||!MingwuLevel(b.mingwu))return false;bool legal=false;for(int s:m->support)if(s&&s==b.spell)legal=true;if(!legal)return false;for(const auto& other:bindings)if(other.mingwu!=b.mingwu&&other.spell==b.spell)return false;}
  return wp<=Maximum(rules,cls);
 }
};
inline void Put(std::vector<std::uint8_t>& out,std::uint32_t value,unsigned bytes){for(unsigned n=0;n<bytes;++n)out.push_back(std::uint8_t(value>>(8*n)));}
inline std::uint32_t Read(const std::uint8_t* in,unsigned count){std::uint32_t value=0;for(unsigned n=0;n<count;++n)value|=std::uint32_t(in[n])<<(8*n);return value;}
inline std::uint32_t Hash(const std::uint8_t* in,unsigned count){std::uint32_t value=2166136261u;for(unsigned n=0;n<count;++n)value=(value^in[n])*16777619u;return value;}
inline std::vector<std::uint8_t> Encode(const State& state){
 if(!state.initialized)return {};std::vector<std::uint8_t> out;out.reserve(210);
 Put(out,0x31305357u,4);Put(out,0,2);Put(out,1,2);Put(out,1,4);Put(out,unsigned(state.wp),4);Put(out,state.recoveryRemainder,4);
 Put(out,state.active,1);Put(out,0,1);
 for(const auto& p:state.skills){Put(out,p.level,2);Put(out,p.experience,4);Put(out,p.cooldownUntil,4);}
 for(int id:state.equipped)Put(out,unsigned(id),4);
 for(const auto& b:state.bindings){Put(out,b.mingwu,2);Put(out,unsigned(b.spell),4);}
 const unsigned total=unsigned(out.size()+4);out[4]=std::uint8_t(total);out[5]=std::uint8_t(total>>8);Put(out,Hash(out.data(),unsigned(out.size())),4);return out;
}
inline bool Decode(const std::uint8_t* p,unsigned size,const Rules& rules,int cls,State& state){
 constexpr unsigned Expected=8+12+2+50+32+102+4;
 if(!p||size!=Expected||Read(p,4)!=0x31305357u||Read(p+4,2)!=size||Read(p+6,2)!=1||Read(p+8,4)!=1||Read(p+size-4,4)!=Hash(p,size-4)||p[21])return false;
 State next;next.initialized=true;next.wp=std::int32_t(Read(p+12,4));next.recoveryRemainder=Read(p+16,4);next.active=p[20];unsigned at=22;
 for(auto& v:next.skills){v.level=std::uint16_t(Read(p+at,2));v.experience=Read(p+at+2,4);v.cooldownUntil=Read(p+at+6,4);at+=10;}
 for(auto& v:next.equipped){v=std::int32_t(Read(p+at,4));at+=4;}
 for(auto& b:next.bindings){if(Read(p+at,2)!=b.mingwu)return false;b.spell=std::int32_t(Read(p+at+2,4));at+=6;}
 // Configuration edits may reduce a real capacity or change the recovery period.
 // Preserve progression and spent energy; never refill on load.
 if(!rules.Valid()||next.wp<0||next.recoveryRemainder>3600000u)return false;
 next.recoveryRemainder%=unsigned(rules.recoveryMs);
 next.wp=(std::min)(next.wp,next.Maximum(rules,cls));
 if(!next.Valid(rules,cls))return false;state=next;return true;
}
}
