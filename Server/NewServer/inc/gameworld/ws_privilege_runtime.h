#pragma once
#include <cstdint>
#include <vector>
#include <ctime>
class CRole;
namespace cqyh::privilege {
inline constexpr unsigned char kSupremeType=7;
inline constexpr unsigned char kSupremeTitle=147;
inline constexpr int kSupremeCostYuanbao=288;
inline constexpr int kSupremeDays=7;
inline constexpr int kSupremeDropBonus=3500; // +0.35 on final_rate
enum class BuyResult{Ok,UnsupportedType,InsufficientFunds,Internal};
class State{
 unsigned char current_=0,previous_=0;
 std::uint32_t expire_=0,start_=0,record_=0;
 std::uint32_t previousExpire_=0,previousStart_=0,previousRecord_=0;
 static void Put(std::vector<std::uint8_t>& p,std::uint32_t n){for(int i=0;i<4;++i)p.push_back(std::uint8_t(n>>(i*8)));}
 static std::uint32_t Read(const std::uint8_t* p){return std::uint32_t(p[0])|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24;}
 static std::uint32_t Check(const std::uint8_t* p,unsigned n){std::uint32_t h=2166136261u;for(unsigned i=0;i<n;++i)h=(h^p[i])*16777619u;return h;}
public:
 void Reset(){*this=State{};}
 unsigned char Current()const{return current_;}
 unsigned char Previous()const{return previous_;}
 std::uint32_t Expire()const{return expire_;}
 std::uint32_t Start()const{return start_;}
 std::uint32_t Record()const{return record_;}
 std::uint32_t PreviousExpire()const{return previousExpire_;}
 std::uint32_t PreviousStart()const{return previousStart_;}
 std::uint32_t PreviousRecord()const{return previousRecord_;}
 bool CanClaim(bool previous,unsigned slot,std::uint32_t now)const{
  if(slot>=28)return false;
  const auto type=previous?previous_:current_;
  const auto start=previous?previousStart_:start_;
  const auto record=previous?previousRecord_:record_;
  auto day=[](std::uint32_t value){std::time_t t=value;std::tm local{};
   if(localtime_s(&local,&t)!=0)return std::int64_t(-1);
   return std::int64_t(_mkgmtime64(&local)/86400);};
  return type==kSupremeType&&start&&now>=start&&day(start)>=0&&
    (previous||Active(now))&&day(now)>=day(start)+slot&&(record&(1u<<slot));
 }
 void MarkClaimed(bool previous,unsigned slot){if(slot<28){auto& r=previous?previousRecord_:record_;r&=~(1u<<slot);}}
 bool Active(std::uint32_t now)const{return current_!=0&&expire_>now;}
 int DropBonus(std::uint32_t now)const{return Active(now)&&current_==kSupremeType?kSupremeDropBonus:0;}
 void ExpireIfNeeded(std::uint32_t now){
  if(current_&&expire_&&expire_<=now){
   previous_=current_;previousExpire_=expire_;previousStart_=start_;previousRecord_=record_;
   current_=0;expire_=0;start_=0;record_=0;
  }
 }
 void ActivateOrRenew(unsigned char type,std::uint32_t now,unsigned days){
  ExpireIfNeeded(now);const std::uint32_t span=days*86400u;
  if(Active(now)&&current_==type){expire_+=span;return;}
  if(Active(now)&&current_!=type){
   previous_=current_;previousExpire_=expire_;previousStart_=start_;previousRecord_=record_;
  }
  current_=type;start_=now;expire_=now+span;record_=0xffffffffu;
 }
 std::vector<std::uint8_t> Save()const{
  std::vector<std::uint8_t> p;Put(p,0x56505357);Put(p,1);
  p.push_back(current_);p.push_back(previous_);p.push_back(0);p.push_back(0);
  Put(p,expire_);Put(p,start_);Put(p,record_);
  Put(p,previousExpire_);Put(p,previousStart_);Put(p,previousRecord_);
  Put(p,Check(p.data(),unsigned(p.size())));return p;
 }
 bool Load(const std::uint8_t* p,unsigned n){
  if(!p||n!=40||Read(p)!=0x56505357||Read(p+4)!=1||Read(p+36)!=Check(p,36))return false;
  State next;next.current_=p[8];next.previous_=p[9];
  next.expire_=Read(p+12);next.start_=Read(p+16);next.record_=Read(p+20);
  next.previousExpire_=Read(p+24);next.previousStart_=Read(p+28);next.previousRecord_=Read(p+32);
  *this=next;return true;
 }
 // Layout mirrors C# 玛法特权描述 for WS outbound 322.
 std::vector<std::uint8_t> Describe(std::uint32_t now)const{
  State snap=*this;snap.ExpireIfNeeded(now);
  std::vector<std::uint8_t> p;
  auto put8=[&](unsigned char v){p.push_back(v);};
  auto put32=[&](std::uint32_t v){for(int i=0;i<4;++i)p.push_back(std::uint8_t(v>>(i*8)));};
  const bool on=snap.Active(now);
  put8(0);
  put8(on?snap.current_:static_cast<unsigned char>(0));
  put32(on?snap.start_:0);
  put32(on?snap.record_:0);
  put8(snap.previous_);
  put32(snap.previous_?snap.previousStart_:0);
  put32(snap.previous_?snap.previousRecord_:0);
  put8(7);
  for(unsigned char t=1;t<=7;++t){put8(t);put32(0);}
  return p;
 }
};
}
class CWsPrivilege{
 cqyh::privilege::State state_;
 bool welcomed_=false;
public:
 void Reset(){state_.Reset();welcomed_=false;}
 cqyh::privilege::State& State(){return state_;}
 const cqyh::privilege::State& State()const{return state_;}
 bool Load(const unsigned char* p,unsigned size);
 std::vector<std::uint8_t> Save()const{return state_.Save();}
 int DropBonus(std::uint32_t now)const{return state_.DropBonus(now);}
 cqyh::privilege::BuyResult Buy(CRole* role,unsigned char type,unsigned char count);
 int Claim(CRole* role,unsigned char period,unsigned char slot);
 int ConfigureBattle(CRole* role,const unsigned char* request,unsigned size);
 void BattleFrame(CRole* role);
 void ForgetBattle(CRole* role);
 void RelocateBattle(CRole* role);
 void ManualBattleInput(CRole* role);
 bool DeferBattleStop(CRole* role);
 bool QueueBattleSpell(CRole* role,const char* packet,bool switched);
 void BattleSync(CRole* role,bool enabled);
 void Sync(CRole* role);
 void OnLogin(CRole* role);
 void Tick(CRole* role);
};
