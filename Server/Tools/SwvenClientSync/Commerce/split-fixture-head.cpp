#include <cstdint>
#include <cstring>
#include <cstdarg>
#include <map>
#include <list>
#include <unordered_map>
#include <vector>
#include <functional>
#include <cstdio>
#include <stdexcept>
#include <string>
using UINT8=uint8_t;using UINT32=uint32_t;using UINT64=uint64_t;using INT32=int32_t;using INT64=int64_t;using BOOL=int;
constexpr int TRUE=1,FALSE=0,errSuccess=1,errAuctionUnknown=2,errItemCannotAuction=3,BUFFER_ATTACH_LEN=64;
constexpr UINT8 easEffective=1,easWaitForPayment=4,easFinished=5;
constexpr int msqlReserveGmmSplit=1,msqlCommitGmmSplit=2,msqlSelectGmmSplitState=3;
namespace WsGmmContract {constexpr UINT8 PartialSaleChannelFlag=0x42,PartialReservedStatus=17;}
struct ItemInfo{UINT64 guid{};INT32 id{},m_nCurDur{},maxDur{};UINT8 bind{};UINT32 Save(char* p)const{std::memcpy(p,this,sizeof(*this));return sizeof(*this);}};
struct Auction{UINT32 m_dwAuctionID{},m_dwSellerRoleID{},m_dwBuyerRoleID{},m_dwStartTime{},m_dwFinishTime{};UINT8 m_byGroupID{1},m_byOpen{0x41},m_byAuctionStatus{1};ItemInfo m_iteminfo;INT64 m_llPrice{},m_llBuyoutPrice{},m_llDepositPrice{};};
bool PlainStack(const Auction* a){return a&&!a->m_iteminfo.bind&&a->m_iteminfo.m_nCurDur>0;}
UINT32 Units(const Auction* a){return a->m_iteminfo.m_nCurDur;}
struct Pool{std::map<UINT32,Auction> values;Auction* New(UINT32 id){return &values[id];}};
struct DbRow{UINT8 status{};INT64 price{};ItemInfo item;};
struct FakeSql{
 std::map<UINT32,DbRow> db;int fail{},commits{},reserves{},reads{};
 BOOL SyncExecSqlStmt(int op,std::nullptr_t,std::nullptr_t,const char* fmt,...){
  va_list a;va_start(a,fmt);BOOL ok=TRUE;
  if(op==msqlReserveGmmSplit){
   (void)va_arg(a,int);UINT32 child=va_arg(a,UINT32);(void)va_arg(a,UINT32);(void)va_arg(a,UINT32);INT64 paid=va_arg(a,INT64);(void)va_arg(a,INT64);(void)va_arg(a,INT64);(void)va_arg(a,UINT32);(void)va_arg(a,UINT32);(void)va_arg(a,int);int state=va_arg(a,int);const char* item=va_arg(a,const char*);UINT32 size=va_arg(a,UINT32);(void)va_arg(a,const char*);
   if(fail==1){fail=0;ok=FALSE;}else if(!db.count(child)){DbRow row;row.status=state;row.price=paid;if(size!=sizeof(ItemInfo))throw std::runtime_error("serialized item size");std::memcpy(&row.item,item,size);db.emplace(child,row);reserves++;}
  }else if(op==msqlCommitGmmSplit){
   UINT32 child=va_arg(a,UINT32);const char* item=va_arg(a,const char*);UINT32 size=va_arg(a,UINT32);INT64 price=va_arg(a,INT64);INT64 buyout=va_arg(a,INT64);int state=va_arg(a,int);UINT32 parent=va_arg(a,UINT32);
   if(price!=buyout||size!=sizeof(ItemInfo))throw std::runtime_error("split SQL fields");
   if(fail==2){fail=0;ok=FALSE;}else{if(db[child].status==17&&db[parent].status==1){db[child].status=state;db[parent].price=price;std::memcpy(&db[parent].item,item,size);commits++;}if(fail==3){fail=0;ok=FALSE;}}
  }else throw std::runtime_error("unknown statement");
  va_end(a);return ok;
 }
 template<class Callback>BOOL SyncExecSqlStmtOwned(int op,Callback cb,const char*,UINT32 child,UINT32 original){
  reads++;if(fail==4){fail=0;return FALSE;}unsigned char packed[9]{};packed[0]=db[child].status;std::memcpy(packed+1,&db[original].price,8);std::list<void*> rows{packed};return cb(rows,nullptr);
 }
};
struct CManageServer{FakeSql sql;static CManageServer& GetInstance(){static CManageServer x;return x;}FakeSql& GetSqlMgr(){return sql;}UINT32 GetGameTime(){return 1800000000;}};
struct CAuctionMgr{
 Pool m_AuctionPool;UINT32 seed=100000;int delivered{};bool mailFail{};
 std::map<UINT32,std::list<Auction*>> m_role_selling_auction_list,m_role_buying_auction_list;
 Auction* GetAuction(UINT32 id){auto it=m_AuctionPool.values.find(id);return it==m_AuctionPool.values.end()?nullptr:&it->second;}
 UINT32 _GetAuctionID(UINT8){return seed++;}
 INT32 PaidGmmMoney(Auction* a){if(mailFail)return errAuctionUnknown;delivered++;a->m_byAuctionStatus=easFinished;return errSuccess;}
 INT32 SplitGmmSale(Auction*,UINT32,UINT32,INT64);
};
#define INF(...) ((void)0)
