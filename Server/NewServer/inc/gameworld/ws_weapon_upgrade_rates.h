#pragma once
#include <array>
#include <string_view>
namespace cqyh { namespace weapon_upgrade_rates {
struct Settings { bool enabled=false;std::array<int,7> percent{{100,100,100,100,100,100,100}}; };
inline std::string_view Trim(std::string_view v){while(!v.empty()&&(v.front()==' '||v.front()=='\t'||v.front()=='\r'))v.remove_prefix(1);while(!v.empty()&&(v.back()==' '||v.back()=='\t'||v.back()=='\r'))v.remove_suffix(1);return v;}
inline bool Parse(std::string_view text,Settings& value){
 if(text.size()>4096)return false;
 if(text.substr(0,3)=="\xEF\xBB\xBF")text.remove_prefix(3);
 Settings result;unsigned seen=0;
 while(!text.empty()){
  const auto at=text.find('\n');const auto line=Trim(text.substr(0,at));if(at==text.npos)text={};else text.remove_prefix(at+1);
  if(line.empty()||line.front()=='#')continue;
  const auto eq=line.find('=');if(eq==line.npos)return false;const auto key=Trim(line.substr(0,eq));const auto digits=Trim(line.substr(eq+1));
  int slot=-1;if(key=="enabled")slot=7;else if(key.size()==5&&key.substr(0,4)=="step"&&key[4]>='1'&&key[4]<='7')slot=key[4]-'1';
  if(slot<0||(seen&(1u<<slot))||digits.empty())return false;
  int n=0;for(char ch:digits){if(ch<'0'||ch>'9'||n>100)return false;n=n*10+ch-'0';}
  if(slot==7){if(n>1)return false;result.enabled=n!=0;}else{if(n<10||n>100||n%10)return false;result.percent[slot]=n;}
  seen|=1u<<slot;
 }
 if(seen!=255)return false;value=result;return true;
}
inline int Percent(const Settings& settings,int currentPoints){return settings.enabled&&currentPoints>=0&&currentPoints<7?settings.percent[currentPoints]:-1;}
inline bool Wins(int percent,unsigned roll100){return percent>=10&&percent<=100&&roll100<100&&roll100<static_cast<unsigned>(percent);}
}}
