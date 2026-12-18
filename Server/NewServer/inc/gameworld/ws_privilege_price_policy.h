#pragma once
#include <string_view>
namespace cqyh { namespace privilege_price {
inline constexpr int Limit=2147483647;
// Operator prices are whole yuanbao; the wallet and current monthly_card Cost use cents.
inline constexpr int WalletUnitsPerYuanbao=100;
struct Settings { int price=288;int days=7; };
inline bool WalletCost(const Settings& settings,int& amount){
 if(settings.price<0||settings.price>Limit/WalletUnitsPerYuanbao)return false;
 amount=settings.price*WalletUnitsPerYuanbao;return true;
}
inline std::string_view Trim(std::string_view v){while(!v.empty()&&(v.front()==' '||v.front()=='\t'||v.front()=='\r'))v.remove_prefix(1);while(!v.empty()&&(v.back()==' '||v.back()=='\t'||v.back()=='\r'))v.remove_suffix(1);return v;}
inline bool Parse(std::string_view text,Settings& value){
 if(text.size()>4096)return false;
 if(text.substr(0,3)=="\xEF\xBB\xBF")text.remove_prefix(3);
 bool found=false,hasDays=false;Settings result;
 while(!text.empty()){
  const auto end=text.find('\n');auto line=Trim(text.substr(0,end));
  if(end==text.npos)text={};else text.remove_prefix(end+1);
  if(line.empty()||line.front()=='#')continue;
  const auto eq=line.find('=');if(eq==line.npos)return false;
  const auto key=Trim(line.substr(0,eq));
  const bool price=key=="supreme_yuanbao";
  if(!price&&key!="supreme_days")return false;
  if(price?found:hasDays)return false;
  auto digits=Trim(line.substr(eq+1));if(digits.empty())return false;
  int n=0;for(char ch:digits){if(ch<'0'||ch>'9'||n>(Limit-(ch-'0'))/10)return false;n=n*10+(ch-'0');}
  if(price){result.price=n;found=true;}else{if(n<1||n>365)return false;result.days=n;hasDays=true;}
 }
 if(!found)return false;value=result;return true;
}
inline bool Parse(std::string_view text,int& value){Settings settings;if(!Parse(text,settings))return false;value=settings.price;return true;}
}}
