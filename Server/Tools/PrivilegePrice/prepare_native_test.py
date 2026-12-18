from pathlib import Path
import sys
r=Path(__file__).resolve().parents[3];c=Path(sys.argv[1]) if len(sys.argv)>1 else Path(r'D:/1.05/compat-audit-20261203/privilege-price');n=c/'native';n.mkdir(parents=True,exist_ok=True);s=(r/'Server/NewServer/src/gameworld/object/ws_privilege_runtime.cpp').read_text(encoding='utf-8')
def method(start):
 at=s.index(start);a=s.index('{',at);depth=1;i=a+1
 while depth:
  if s[i]=='{':depth+=1
  elif s[i]=='}':depth-=1
  i+=1
 return s[at:i]
body=method('cqyh::privilege::BuyResult CWsPrivilege::Buy(');reader=method('bool WsReadSupremeSettings(')
pre=r'''
#include <cassert>
#include <cstdio>
#include <cerrno>
#include <string>
#include <fstream>
#include <filesystem>
#include <iostream>
#include "ws_privilege_runtime.h"
#include "ws_privilege_price_policy.h"
#define ERR(...) ((void)0)
enum{MONEYTYPE_04=3,MONEYLOG_REAL_MONEY_SHOP=1,errSuccess=1};
struct Bag{long long funds{500};int calls{};bool fail{};long long GetMoney(int type){assert(type==3);return funds;}int SubMoney(int type,int amount,int reason,int){assert(type==3&&reason==1&&amount>0);++calls;if(fail||amount>funds)return 0;funds-=amount;return 1;}};
int titleTemplate=1;const int* GetTitleTemplate(int){return &titleTemplate;}
struct Title{int adds{},deletes{};unsigned expiry{};bool present{};bool SetTitleExpiry(int,unsigned value){++adds;present=true;expiry=value;return true;}bool IsTitleExist(int){return present;}void DeleteTitle(int,int){++deletes;present=false;}void AddTitle(int){++adds;present=true;}};
class CRole{public:Bag bag;Title title;int syncs{};Bag*GetItemBag(){return &bag;}Title&GetTitle(){return title;}};
struct CGameWorld{static CGameWorld&GetInstance(){static CGameWorld w;return w;}unsigned GetGameTime(){return 1000;}};
void CWsPrivilege::Sync(CRole*role){++role->syncs;}
'''
code=pre+reader+'\nbool WsReadSupremePrice(int& p){cqyh::privilege_price::Settings v;if(!WsReadSupremeSettings(v))return false;p=v.price;return true;}\n'+body+r'''
const std::filesystem::path config="commonconfig/setting/ws_privilege_price.txt";
void Write(const std::string&s){std::ofstream f(config,std::ios::binary);f<<s;}
int main(){using R=cqyh::privilege::BuyResult;int checks=0;std::filesystem::create_directories(config.parent_path());std::filesystem::remove(config);
 {CWsPrivilege v;CRole r;assert(v.Buy(&r,7,1)==R::Ok&&r.bag.funds==312&&r.bag.calls==1&&v.State().Current()==7);auto expires=v.State().Expire();assert(v.Buy(&r,7,1)==R::Ok&&r.bag.funds==124&&v.State().Expire()==expires+7*86400);checks+=2;}
 for(int price:{0,1,188,500,10000,2147483647}){Write("supreme_yuanbao="+std::to_string(price));CWsPrivilege v;CRole r;r.bag.funds=price;assert(v.Buy(&r,7,1)==R::Ok&&r.bag.funds==0&&r.bag.calls==(price?1:0)&&r.title.adds==1&&r.syncs==1&&v.State().Current()==7);++checks;}
 {Write("supreme_yuanbao=501");CWsPrivilege v;CRole r;auto before=v.Save();assert(v.Buy(&r,7,1)==R::InsufficientFunds&&v.Save()==before&&r.bag.funds==500&&!r.bag.calls&&!r.title.adds);++checks;}
 {Write("supreme_yuanbao=100");CWsPrivilege v;CRole r;r.bag.fail=true;auto before=v.Save();assert(v.Buy(&r,7,1)==R::InsufficientFunds&&v.Save()==before&&r.bag.funds==500&&!r.title.adds);++checks;}
 for(std::string text:std::initializer_list<std::string>{"","supreme_yuanbao=-1","supreme_yuanbao=1.5","supreme_yuanbao=2147483648","supreme_yuanbao=188\nsupreme_yuanbao=0","wrong=188",std::string(4097,' '),"supreme_yuanbao=abc"}){Write(text);CWsPrivilege v;CRole r;auto before=v.Save();assert(v.Buy(&r,7,1)==R::Internal&&v.Save()==before&&r.bag.funds==500&&!r.bag.calls&&!r.title.adds);++checks;}
 {Write("supreme_yuanbao=500");int p=0;assert(WsReadSupremePrice(p)&&p==500);Write("\xef\xbb\xbf# price\r\nsupreme_yuanbao = 18\r\n");assert(WsReadSupremePrice(p)&&p==18);checks+=2;}
 {Write("supreme_yuanbao=100");CWsPrivilege v;CRole r;assert(v.Buy(&r,6,1)==R::UnsupportedType&&r.bag.funds==500&&!r.bag.calls);++checks;}
 for(int days:{1,7,365}){Write("supreme_yuanbao=100\nsupreme_days="+std::to_string(days));CWsPrivilege v;CRole r;assert(v.Buy(&r,7,1)==R::Ok&&v.State().Expire()==1000+days*86400&&r.title.expiry==v.State().Expire());assert(v.Buy(&r,7,1)==R::Ok&&r.title.expiry==v.State().Expire()&&v.State().Expire()==1000+2*days*86400&&!r.title.deletes);checks+=2;}
 for(std::string bad:{"0","366","-1","1.5","7\nsupreme_days=14"}){Write("supreme_yuanbao=100\nsupreme_days="+bad);CWsPrivilege v;CRole r;auto before=v.Save();assert(v.Buy(&r,7,1)==R::Internal&&r.bag.funds==500&&!r.bag.calls&&v.Save()==before);++checks;}
 std::filesystem::remove(config);std::cout<<checks<<" actual purchase/config/money/state checks passed\n";
}
'''
(n/'native-test.cpp').write_text(code,encoding='utf-8');(n/'native-test.cmd').write_text(f'''@echo off
call "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul
cd /d "{n}"
cl /nologo /std:c++20 /EHsc /source-charset:utf-8 /execution-charset:gbk /I"{r}/Server/NewServer/inc/gameworld" native-test.cpp /Fe:native-test.exe
if errorlevel 1 exit /b 1
native-test.exe
exit /b %errorlevel%
''',encoding='utf-8')
