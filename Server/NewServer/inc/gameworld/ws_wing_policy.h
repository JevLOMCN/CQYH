#pragma once
#include <array>
#include <string>
#include <sstream>
#include <set>
#include <climits>
#include <cstdint>
#include <cstdlib>
namespace cqyh::appearance {
// Earned forms 39502, 39503 and 39504 use bits 1, 2 and 3 of the saved wing mask.
constexpr std::uint32_t WithEarnedWingMilestones(std::uint32_t owned, int level)
{
    if (level >= 20) owned |= 1u << 1;
    if (level >= 40) owned |= 1u << 2;
    if (level >= 60) owned |= 1u << 3;
    return owned;
}

// Explicit user-approved defaults, not recovered original-server formulas.
struct WingPolicy {
 int monsterCycleMs=10000,monsterDurationMs=5000,monsterRate=500,redMoonRate=1500;
 int shieldRate=3000,shieldDurationMs=10000,featherRate=1000,delayedMainRate=1000;
 std::set<int> redMoonFlesh{1098,1099,1101,1109,1110,1111,1113,1119,1120,1121,1122};
 bool ParseLine(std::string line){
  const auto hash=line.find('#');if(hash!=std::string::npos)line.resize(hash);
  if(line.find_first_not_of(" \t\r\n")==std::string::npos)return true;
  const auto eq=line.find('=');if(eq==std::string::npos)return false;
  auto trim=[](std::string s){auto a=s.find_first_not_of(" \t\r");if(a==std::string::npos)return std::string{};return s.substr(a,s.find_last_not_of(" \t\r")-a+1);};
  const auto key=trim(line.substr(0,eq)),val=trim(line.substr(eq+1));
  if(key=="RedMoonFleshNpcIds"){std::set<int> next;std::istringstream in(val);std::string one;while(std::getline(in,one,',')){one=trim(one);if(one.empty())return false;char* end=nullptr;auto n=std::strtoll(one.c_str(),&end,10);if(!end||*end||n<=0||n>INT_MAX)return false;next.insert(int(n));}redMoonFlesh=next;return true;}
  char* end=nullptr;auto n=std::strtoll(val.c_str(),&end,10);if(val.empty()||!end||*end||n<0||n>600000)return false;
  int* target=nullptr;int max=10000;
  if(key=="MonsterCycleMs"){target=&monsterCycleMs;max=600000;}
  else if(key=="MonsterDurationMs"){target=&monsterDurationMs;max=600000;}
  else if(key=="MonsterRate")target=&monsterRate;
  else if(key=="RedMoonRate")target=&redMoonRate;
  else if(key=="ShieldRate")target=&shieldRate;
  else if(key=="ShieldDurationMs"){target=&shieldDurationMs;max=600000;}
  else if(key=="FeatherRate")target=&featherRate;
  else if(key=="DelayedMainRate")target=&delayedMainRate;
  else return false;
  if(n>max||((key=="MonsterCycleMs"||key=="ShieldDurationMs")&&n==0))return false;*target=int(n);return true;
 }
 bool Valid()const{return monsterCycleMs>0&&monsterDurationMs<=monsterCycleMs&&shieldDurationMs>0;}
};
}
