from pathlib import Path
import subprocess
r=Path(__file__).parent
prefix=r'''
#include <cstdint>
#include <cstring>
#include <vector>
#include <cassert>
#include <cstdio>
using UINT32=std::uint32_t;using INT32=std::int32_t;
constexpr UINT32 NA_TITLE_EXPIRE_TIME=0xffffffff;constexpr int errSuccess=0,errItemCannotUse=1,cltTvShow=3;constexpr bool FALSE=false;
namespace cqyh::privilege {constexpr int kSupremeTitle=147,kSupremeType=7;}
struct TITLE {int m_nTemplateID;INT32 m_nExpireTime;};
bool validTemplate=true;bool GetTitleTemplate(int id){return validTemplate&&id==147;}
struct CGameWorld{static CGameWorld& GetInstance(){static CGameWorld x;return x;}UINT32 GetGameTime(){return 1800000000;}};
struct Titles{std::vector<TITLE> list;size_t at=0;bool grant=true;int calls=0;UINT32 until=0;TITLE* First(){at=0;return list.empty()?nullptr:&list[at];}TITLE* Next(){return ++at<list.size()?&list[at]:nullptr;}bool SetTitleExpiry(int id,UINT32 expiry){++calls;until=expiry;if(grant)list.push_back({id,INT32(expiry)});return grant;}};
struct State {bool active=false;int current=0;bool Active(UINT32)const{return active;}int Current()const{return current;}};
struct Priv{State value;const State& State()const{return value;}};
struct Role{Titles titles;Priv priv;Titles& GetTitle(){return titles;}Priv& GetWsPrivilege(){return priv;}int GetSessionID(){return 1;}int GetObjID(){return 1;}};
struct CCliMessageHandler{int sync=0,save=0,chat=0;static CCliMessageHandler& GetInstance(){static CCliMessageHandler h;return h;}void DoSyncTitle(Role*){++sync;}void DoSaveRole(Role*,bool){++save;}void DoChatMessage(int,const char*,int,int,int,const char* text,int n){assert(n==strlen(text)+1);++chat;}};
struct Bag{Role role;Role* m_pOwner=&role;int consumed=0;void _OnUseItemSuccess(int,int,void*){++consumed;}int Use(){int giftId=1410104,conslot=1,itemslot=0;void* item=nullptr;
'''
suffix=r'''
return 99;}};
int main(){int checks=0;auto run=[&](bool active,int current,int existing,UINT32 until,bool grant,bool expect){Bag bag;bag.role.priv.value={active,current};bag.role.titles.grant=grant;if(existing)bag.role.titles.list.push_back({existing,INT32(until)});auto& h=CCliMessageHandler::GetInstance();h={};auto old=bag.role.titles.list;int result=bag.Use();assert((result==errSuccess)==expect);assert(bag.consumed==(expect?1:0));assert(h.save==(expect?1:0));if(expect){assert(bag.role.titles.until==1800000000u+604800u);assert(h.sync==1&&h.chat==1);}else{assert(bag.role.titles.list.size()==old.size());if(active&&current==7||existing==147&&until>1800000000u)assert(h.sync==1&&h.chat==1);}++checks;};
for(int current=0;current<8;++current)for(int existing: {0,131,147})for(UINT32 until:{0u,1799999999u,1800000001u,0xffffffffu})for(bool active:{false,true})for(bool grant:{false,true}){bool duplicate=(active&&current==7)||(existing==147&&(until==0xffffffffu||until>1800000000u));run(active,current,existing,until,grant,!duplicate&&grant);}
validTemplate=false;run(false,0,0,0,true,false);
printf("PASS %d actual 1410104 branch boundary checks\n",checks);}
'''
branch=(r/'item_bag.1410104.branch.txt').read_text(encoding='utf-8');(r/'title-branch-check.cpp').write_text(prefix+branch+suffix,encoding='utf-8')
