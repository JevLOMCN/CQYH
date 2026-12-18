#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <vector>
#include "D:/1.05/1.05CQYH/CQYH/Server/Common/define/ws_rank_policy.h"
using UINT8=uint8_t;using UINT16=uint16_t;using UINT32=uint32_t;using UINT64=uint64_t;using INT32=int32_t;using INT64=int64_t;using BOOL=int;constexpr BOOL FALSE=0,TRUE=1;constexpr int ROLE_NAME_LEN=32,GUILD_NAME_LEN=25,cltTvShow=3,m2c_query_ranklist=661;
struct PACKET_BUFFER{};
#pragma pack(push,1)
struct M2C_QUERY_RANKLIST {UINT16 wMsg;UINT8 byRankListType;UINT16 wSelfRank,wLastSelfRank;INT32 nTotalPage;INT64 llKey[10],llValue[10];UINT16 wLastRank[10];};
#pragma pack(pop)
static_assert(sizeof(M2C_QUERY_RANKLIST)==191);
struct MS_ROLE_DATA{UINT32 dwRoleID=0,dwGuildID=0;UINT8 byGroup=1,byClass=0,bySex=1,byVIPLevel=0;char szRoleName[32]{};};
struct MS_ONLINE_ROLE_DATA{MS_ROLE_DATA* pRoleData{};UINT32 dwCliSessionID=123;};
struct BASE_LIST_NODE{BASE_LIST_NODE* pPrev=nullptr;BASE_LIST_NODE* pNext=nullptr;};struct RANK_NODE:BASE_LIST_NODE{INT64 llKey=0,llValue=0;int nSelfRank=0,nLastRank=0;};
struct CBaseList{BASE_LIST_NODE head,rear;CBaseList(){head.pNext=&rear;rear.pPrev=&head;}BASE_LIST_NODE& Head(){return head;}BASE_LIST_NODE& Rear(){return rear;}void Push(RANK_NODE* n){n->pPrev=rear.pPrev;n->pNext=&rear;rear.pPrev->pNext=n;rear.pPrev=n;}};
struct CRoleDataMgr{std::map<UINT32,MS_ROLE_DATA> roles;static CRoleDataMgr& GetInstance(){static CRoleDataMgr r;return r;}MS_ROLE_DATA* FindRole(UINT32 id){auto it=roles.find(id);return it==roles.end()?nullptr:&it->second;}};
struct CMsGuild{UINT32 id=0,leader=0;int group=1;const char* GetName(){return "real-guild";}UINT32 GetID(){return id;}UINT32 GetLeaderID(){return leader;}int GetSvrGroup(){return group;}};
struct CMsGuildMgr{std::map<UINT32,CMsGuild> guilds;static CMsGuildMgr& GetInstance(){static CMsGuildMgr g;return g;}CMsGuild* FindGuildByID(UINT32 id){auto i=guilds.find(id);return i==guilds.end()?nullptr:&i->second;}};
struct CRankListMgr{std::map<int,std::unique_ptr<CBaseList>> lists;std::vector<std::unique_ptr<RANK_NODE>> nodes;static CRankListMgr& GetInstance(){static CRankListMgr m;return m;}CBaseList* GetRankList(int group,int type){return lists[type].get();}void Add(int type,UINT32 id,INT64 value,int last){auto n=std::make_unique<RANK_NODE>();n->llKey=id;n->llValue=value;n->nLastRank=last;lists[type]->Push(n.get());nodes.push_back(std::move(n));}};
struct Allocator{void* Alloc(size_t n){return ::operator new(n);}void Free(PACKET_BUFFER* p){::operator delete(p);}};
bool IsValidGroup(int group){return group==1;}void strxcpy(char* dest,const char* src,size_t size){std::strncpy(dest,src,size-1);dest[size-1]=0;}
struct Handler{Allocator allocator;Allocator* m_pPacketAllocator=&allocator;M2C_QUERY_RANKLIST last{};int notices=0,guildNames=0;std::vector<std::vector<char>> identities;BOOL _SendClient(UINT32,PACKET_BUFFER* p,UINT32 size){assert(size==sizeof(last));memcpy(&last,p,size);m_pPacketAllocator->Free(p);return TRUE;}void DoWsCommerceSend(UINT32,UINT16 op,const char* data,UINT32 size){assert(op==905&&size==68);identities.emplace_back(data,data+size);}void DoClientGuildQueryName(UINT32,CMsGuild* g,UINT32){assert(g);guildNames++;}void DoClientChatMessageToTarget(UINT32,const char*,UINT32,UINT32,int,const char*,int){notices++;}BOOL Query(MS_ONLINE_ROLE_DATA* pOnlineRole,INT32 nRankListType,INT32 nPageNum){M2C_QUERY_RANKLIST* pMsg=nullptr;INT32 nativeType=-1,wsType=-1;
#include "D:/1.05/1.05CQYH/CQYH/Server/NewServer/src/manageserver/ranklist/ws_current_rank_query.inc"
return FALSE;}};
int main(int argc,char**){if(argc>1){for(int type=0;type<91;type++)std::cout<<type<<","<<cqyh::ranking::CurrentNative(type)<<","<<cqyh::ranking::CurrentClass(type)<<","<<cqyh::ranking::CurrentIsLevel(type)<<std::endl;return 0;}int checks=0;auto check=[&](bool ok){checks++;assert(ok);};auto& lists=CRankListMgr::GetInstance();for(int i=0;i<rlTotal;i++)lists.lists[i]=std::make_unique<CBaseList>();auto& roles=CRoleDataMgr::GetInstance().roles;for(UINT32 i=1;i<=28;i++){auto& r=roles[i];r.dwRoleID=i;r.byClass=(i-1)%7;r.dwGuildID=77;strxcpy(r.szRoleName,"own-fixture",32);}roles[30]=roles[1];roles[30].byGroup=2;roles[30].dwRoleID=30;auto& gs=CMsGuildMgr::GetInstance().guilds;gs[77]={77,1,1};gs[79]={79,2,2};
for(int i=1;i<=28;i++)lists.Add(rlPower,i,10000-i,29-i);lists.Add(rlPower,30,1,40);lists.Add(rlPower,35,0,41);roles.erase(11);Handler h;MS_ONLINE_ROLE_DATA online{&roles[20]};auto query=[&](int type,int page){h.identities.clear();h.guildNames=0;int native=cqyh::ranking::CurrentNative(type);return h.Query(&online,cqyh::ranking::CurrentMarker|(type<<8)|(native<0?255:native),page);};
for(int page=0;page<4;page++){check(query(10,page));check((h.last.nTotalPage&~cqyh::ranking::CurrentCountMarker)==27);check(h.last.byRankListType==(128|10));for(int slot=0;slot<10;slot++){auto key=h.last.llKey[slot];check(key!=11&&key!=30&&key!=35);if(key)check(roles.count((UINT32)key));}if(page==3)check(h.identities.empty());for(auto& identity:h.identities){UINT32 id=0;memcpy(&id,identity.data()+64,4);check(id==77);}}
for(int cls=0;cls<7;cls++){int type=1+cls,native=cqyh::ranking::CurrentNative(type);for(auto& r:roles)lists.Add(native,r.first,60,r.first);check(query(type,0));for(auto key:h.last.llKey)if(key)check(roles[(UINT32)key].byClass==cls);check(h.last.nTotalPage>cqyh::ranking::CurrentCountMarker);}
lists.Add(rlGuild_Pow,77,5000,2);lists.Add(rlGuild_Pow,78,4000,1);lists.Add(rlGuild_Pow,79,3000,3);check(query(76,0));check((h.last.nTotalPage&~cqyh::ranking::CurrentCountMarker)==1&&h.last.llKey[0]==77&&h.guildNames==1&&h.identities.size()==1);check(query(76,1));check(h.last.llKey[0]==0&&h.guildNames==0);
for(int type=0;type<89;type++){int before=h.notices;check(query(type,0));check((h.notices>before)==(cqyh::ranking::CurrentNative(type)<0));}
check(!query(10,500));check(!query(10,-1));for(int old=0;old<128;old++){int n=cqyh::ranking::Native(old),got=-1,ws=-1;if(n>=0)check(cqyh::ranking::Decode(cqyh::ranking::WsMarker|(old<<8)|n,got,ws)&&got==n&&ws==old);}
std::cout<<"{\"production_include_checks\":"<<checks<<",\"passed\":true,\"gui_verified\":false}"<<std::endl;}

