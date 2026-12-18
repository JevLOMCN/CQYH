#pragma once
#include "ws_dragon_effects.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>
namespace cqyh { namespace dragon {
inline constexpr int Parts[8]={0,1,3,6,7,8,9,10};
inline constexpr int RecordMaximum=6;
inline int PartIndex(int part){for(int i=0;i<8;++i)if(Parts[i]==part)return i;return -1;}
enum class Result {Ok,Locked,Invalid,Already,Material,Money,NoRecord,NotFull,Failed};
struct Cost {int coin=0;std::array<int,3> items{},counts{};};
// Costs are the current client physique_breakthrough.txt / physique_wash.txt.
inline Cost AwakeningCost(int stage){return stage==1?Cost{50000,{90500,90502,0},{1,1,0}}:stage==2?Cost{500000,{90500,90502,0},{5,2,0}}:stage==3?Cost{3000000,{90500,90502,0},{10,3,0}}:Cost{};}
inline Cost WashCost(int mode){return mode==1?Cost{10000,{90500,0,0},{2,0,0}}:mode==2?Cost{500000,{90500,90506,0},{15,8,0}}:mode==3?Cost{250000,{90500,90504,0},{8,8,0}}:Cost{};}
struct Entry {int id=0,value=0;};
struct Part {std::uint8_t level=0;std::array<Entry,6> entries{};};
using Set=std::array<Part,8>;
inline bool Same(const Part& a,const Part& b){if(a.level!=b.level)return false;for(int i=0;i<6;++i)if(a.entries[i].id!=b.entries[i].id||a.entries[i].value!=b.entries[i].value)return false;return true;}
inline int Width(const Entry& e){const auto* t=FindEffect(e.id);return t?t->width:0;}
inline void Put(std::vector<std::uint8_t>& b,std::size_t at,std::uint32_t n,int count){for(int i=0;i<count;++i)b[at+i]=std::uint8_t(n>>(8*i));}
inline std::uint32_t Read(const std::uint8_t* p,int n){std::uint32_t v=0;for(int i=0;i<n;++i)v|=std::uint32_t(p[i])<<(8*i);return v;}
inline std::uint32_t Hash(const std::uint8_t* p,std::size_t n){std::uint32_t h=2166136261u;for(std::size_t i=0;i<n;++i)h=(h^p[i])*16777619u;return h;}
inline bool Utf8(const char* name,std::size_t length){
 const auto* p=reinterpret_cast<const unsigned char*>(name);for(std::size_t i=0;i<length;){const unsigned c=p[i++];if(c<128)continue;const int n=c>=194&&c<=223?1:c>=224&&c<=239?2:c>=240&&c<=244?3:-1;if(n<0||i+n>length)return false;const unsigned next=p[i];if((c==224&&next<160)||(c==237&&next>=160)||(c==240&&next<144)||(c==244&&next>=144))return false;for(int j=0;j<n;++j)if((p[i++]&192)!=128)return false;}return true;
}
class State {
 bool enabled_=false;
 std::uint8_t records_=4;
 Set current_{};
 std::array<Set,RecordMaximum> saved_{};
 std::array<std::array<char,16>,RecordMaximum> names_{};
 static bool ValidPart(const Part& p,int cls,bool strictRange=true){
  if(p.level>3)return false;
  for(int side=0;side<2;++side)for(int slot=0;slot<3;){
   const auto& e=p.entries[side*3+slot];
   if(slot>=p.level){if(e.id||e.value)return false;++slot;continue;}
   const auto* t=FindEffect(e.id);const int q=QualityOf(e.id);
   if(!t||q<1||q>4||!t->power[q-1]||t->side!=side||!(t->clsMask&(1<<cls))||t->width<1||t->width>2||slot+t->width>p.level||e.value<-10000000||e.value>10000000||(strictRange&&(e.value<t->min[q-1]||e.value>t->max[q-1])))return false;
   if(t->width==2){const auto& occupied=p.entries[side*3+slot+1];if(occupied.id||occupied.value)return false;}
   slot+=t->width;
  }return true;
 }
 template<class Random> static Entry Roll(int cls,int side,int width,Random& random){
  // Reference quality draw is uniform among four series. Per-effect ranges
  // absent from the client are explicitly reconstructed in the catalog.
  const int q=1+random(4);int total=0;
  for(const auto& t:Catalog())if(t.side==side&&(t.clsMask&(1<<cls))&&t.width<=width&&t.power[q-1]>0)total+=t.weight;
  if(total<=0)return {};
  int selected=random(total);
  for(const auto& t:Catalog())if(t.side==side&&(t.clsMask&(1<<cls))&&t.width<=width&&t.power[q-1]>0){
   if(selected<t.weight){const auto span=std::int64_t(t.max[q-1])-t.min[q-1]+1;if(span<=0||span>2147483647)return {};return {t.wireID[q-1],t.min[q-1]+random(int(span))};}selected-=t.weight;
  }return {};
 }
 static void WirePart(std::vector<std::uint8_t>& b,std::size_t at,int part,const Part& p,const std::array<bool,6>& active){
  b[at]=std::uint8_t(part);
  for(int i=0;i<6;++i)Put(b,at+1+i*4,active[i]?1:0,4);
  for(int i=0;i<6;++i){const auto& e=p.entries[i];const int width=Width(e);Put(b,at+25+i*12,width?width:(i%3>0&&Width(p.entries[i-1])==2?1:0),4);Put(b,at+29+i*12,e.id,4);Put(b,at+33+i*12,e.value,4);}
 }
public:
 bool Enabled()const{return enabled_;} bool Activate(){if(enabled_)return false;enabled_=true;return true;}
 int Records()const{return records_;} const Set& Current()const{return current_;}
 const Part* Get(int part)const{int i=PartIndex(part);return i<0?nullptr:&current_[i];}
 const Part* Record(int record,int part)const{int i=PartIndex(part);return i<0||record<0||record>=records_?nullptr:&saved_[record][i];}
 template<class Random,class Pay> Result Awaken(int part,int stage,int cls,Random random,Pay pay){
  const int index=PartIndex(part);if(!enabled_)return Result::Locked;if(index<0||cls<0||cls>6||stage<1||stage>3)return Result::Invalid;
  if(stage<=current_[index].level)return Result::Already;if(stage!=current_[index].level+1)return Result::Invalid;
  auto next=current_[index];next.level=std::uint8_t(stage);
  for(int side=0;side<2;++side){const auto e=Roll(cls,side,1,random);if(!e.id)return Result::Failed;next.entries[side*3+stage-1]=e;}
  if(!ValidPart(next,cls))return Result::Failed;const auto paid=pay(AwakeningCost(stage));if(paid!=Result::Ok)return paid;current_[index]=next;return Result::Ok;
 }
 template<class Random,class Pay> Result Wash(int part,int mode,int lock,int cls,Random random,Pay pay){
  const int index=PartIndex(part);if(!enabled_)return Result::Locked;if(index<0||cls<0||cls>6||mode<1||mode>3)return Result::Invalid;
  const auto& old=current_[index];if(!old.level)return Result::Locked;
  std::array<bool,6> keep{};
  if(mode==2){if(lock!=0&&lock!=4)return Result::Invalid;for(int i=0;i<3;++i)keep[(lock==0?0:3)+i]=true;}
  if(mode==3){if(lock<0||lock>=6||lock%3>=old.level)return Result::Invalid;int start=lock;if(!old.entries[start].id&&start%3&&Width(old.entries[start-1])==2)--start;keep[start]=true;if(Width(old.entries[start])==2)keep[start+1]=true;}
  Part next;next.level=old.level;for(int i=0;i<6;++i)if(keep[i])next.entries[i]=old.entries[i];
  for(int side=0;side<2;++side)for(int s=0;s<old.level;){const int i=side*3+s;if(keep[i]){++s;continue;}const int width=s+1<old.level&&!keep[i+1]?2:1;auto e=Roll(cls,side,width,random);if(!e.id)return Result::Failed;next.entries[i]=e;s+=Width(e);}
  if(!ValidPart(next,cls))return Result::Failed;const auto paid=pay(WashCost(mode));if(paid!=Result::Ok)return paid;current_[index]=next;return Result::Ok;
 }
 Result RecordPart(int part,int record){const int i=PartIndex(part);if(!enabled_)return Result::Locked;if(i<0||record<0||record>=records_)return Result::Invalid;if(current_[i].level!=3)return Result::NotFull;saved_[record][i]=current_[i];return Result::Ok;}
 template<class Pay> Result Restore(int part,int record,Pay pay){const int i=PartIndex(part);if(!enabled_)return Result::Locked;if(i<0||record<0||record>=records_)return Result::Invalid;if(saved_[record][i].level!=3)return Result::NoRecord;if(Same(current_[i],saved_[record][i]))return Result::Already;auto r=pay(Cost{0,{90500,0,0},{1,0,0}});if(r!=Result::Ok)return r;current_[i]=saved_[record][i];return Result::Ok;}
 template<class Pay> Result RestoreAll(int record,int mode,Pay pay){if(!enabled_)return Result::Locked;if(record<0||record>=records_||mode<0||mode>1)return Result::Invalid;int n=0;for(int i=0;i<8;++i)if(saved_[record][i].level==3&&!Same(current_[i],saved_[record][i]))++n;if(!n)return Result::Already;auto r=pay(mode?Cost{0,{91212,0,0},{1,0,0}}:Cost{0,{90500,0,0},{n,0,0}});if(r!=Result::Ok)return r;for(int i=0;i<8;++i)if(saved_[record][i].level==3)current_[i]=saved_[record][i];return Result::Ok;}
 Result Rename(int record,const char* name,std::size_t length){if(!enabled_)return Result::Locked;if(record<0||record>=records_||!name||!length||length>=16||!Utf8(name,length))return Result::Invalid;for(std::size_t i=0;i<length;++i)if(static_cast<unsigned char>(name[i])<32||name[i]=='<'||name[i]=='>')return Result::Invalid;names_[record].fill(0);std::memcpy(names_[record].data(),name,length);return Result::Ok;}
 template<class Pay> Result Expand(Pay pay,int price=5000000){if(!enabled_)return Result::Locked;if(price<=0)return Result::Locked;if(records_>=RecordMaximum)return Result::Already;auto r=pay(Cost{price,{},{}});if(r!=Result::Ok)return r;++records_;return Result::Ok;}
 template<class Tier> std::array<bool,6> Active(int part,Tier tier)const {std::array<bool,6> a{};const auto* p=Get(part);if(!enabled_||!p)return a;for(int i=0;i<6;++i){const auto& e=p->entries[i];if(e.id)a[i]=tier(part)>=(QualityOf(e.id)==1?1:2);}return a;}
 template<class Tier> ActiveEffects Effects(Tier tier)const{ActiveEffects out;for(int part:Parts){const auto active=Active(part,tier);const auto* p=Get(part);for(int i=0;i<6;++i)if(active[i])out.push_back({p->entries[i].id,p->entries[i].value});}return out;}
 template<class Tier> int Power(Tier tier)const{int n=0;for(const auto& e:Effects(tier))if(const auto* t=FindEffect(e.id))n+=t->power[QualityOf(e.id)-1];return n;}
 template<class Tier> int Inheritance(Tier tier,const std::array<int,4>& value={8,12,18,25})const{int n=0;for(int part:Parts){const auto* p=Get(part);if(p->level!=3)continue;const auto active=Active(part,tier);bool all=true;int lowest=4;for(int i=0;i<6;++i)if(p->entries[i].id){if(!active[i])all=false;lowest=(std::min)(lowest,QualityOf(p->entries[i].id));}if(all)n+=value[lowest-1];}return n;}
 template<class Tier> std::vector<std::uint8_t> Snapshot(Tier tier)const{
  int count=0;for(int r=0;r<records_;++r)for(int i=0;i<8;++i)if(saved_[r][i].level==3)++count;
  std::vector<std::uint8_t> b(136+8*97+count*50);Put(b,0,326,2);Put(b,2,std::uint32_t(b.size()),2);b[4]=enabled_;b[5]=8;b[6]=std::uint8_t(count);b[7]=records_;
  for(int i=0;i<records_;++i)std::memcpy(b.data()+8+i*16,names_[i].data(),16);
  for(int i=0;i<8;++i)WirePart(b,136+i*97,Parts[i],current_[i],Active(Parts[i],tier));
  std::size_t at=136+8*97;for(int r=0;r<records_;++r)for(int i=0;i<8;++i)if(saved_[r][i].level==3){b[at]=std::uint8_t(r);b[at+1]=std::uint8_t(Parts[i]);for(int s=0;s<6;++s){Put(b,at+2+s*8,saved_[r][i].entries[s].id,4);Put(b,at+6+s*8,saved_[r][i].entries[s].value,4);}at+=50;}return b;
 }
 template<class Tier> std::vector<std::uint8_t> Acknowledge(int part,int effect,Tier tier)const{const auto* p=Get(part);if(!p)return {};std::vector<std::uint8_t> b(100);Put(b,0,327,2);b[2]=std::uint8_t(effect);WirePart(b,3,part,*p,Active(part,tier));return b;}
 std::vector<std::uint8_t> Save()const{
  constexpr unsigned size=16+RecordMaximum*16+(1+RecordMaximum)*8*(1+6*8);std::vector<std::uint8_t>b(size);Put(b,0,0x31304744,4);Put(b,4,size,2);b[6]=1;b[7]=enabled_;b[8]=records_;std::size_t at=16;
  for(const auto& name:names_){std::memcpy(b.data()+at,name.data(),16);at+=16;}
  auto write=[&](const Set& set){for(const auto& p:set){b[at++]=p.level;for(const auto& e:p.entries){Put(b,at,e.id,4);Put(b,at+4,e.value,4);at+=8;}}};write(current_);for(const auto& set:saved_)write(set);Put(b,12,(Hash(b.data(),12)^Hash(b.data()+16,b.size()-16)),4);return b;
 }
 bool Load(const std::uint8_t* b,std::size_t length,int cls){
  constexpr unsigned size=16+RecordMaximum*16+(1+RecordMaximum)*8*(1+6*8);if(!b||length!=size||Read(b,4)!=0x31304744||Read(b+4,2)!=size||b[6]!=1||b[7]>1||b[8]<4||b[8]>RecordMaximum||cls<0||cls>6||Read(b+12,4)!=(Hash(b,12)^Hash(b+16,size-16)))return false;
  State next;next.enabled_=b[7]!=0;next.records_=b[8];std::size_t at=16;for(auto& name:next.names_){std::memcpy(name.data(),b+at,16);at+=16;if(name[15]||!Utf8(name.data(),std::strlen(name.data())))return false;}
  // Range tuning affects future rolls. Existing valid IDs/qualities retain
  // their earned value when the operator changes the defaults file.
  auto read=[&](Set& set){for(auto& p:set){p.level=b[at++];for(auto& e:p.entries){e.id=int(Read(b+at,4));e.value=int(Read(b+at+4,4));at+=8;}if(!ValidPart(p,cls,false))return false;}return true;};if(!read(next.current_))return false;for(auto& set:next.saved_)if(!read(set))return false;*this=next;return true;
 }
};
}}


