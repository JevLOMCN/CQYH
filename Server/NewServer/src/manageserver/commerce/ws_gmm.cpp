#include "stdafx.h"
#include "ws_system_mail_text.h"
#include "commerce/ws_gmm.h"
#include "ws_commerce_message.h"
#include "auction/auction_mgr.h"
#include "message_handler.h"
#include "manageserver.h"
#include "role_data.h"
#include "role_data_mgr.h"
#include "onlinerole/online_role_data_mgr.h"
#include "mail/mail_mgr.h"
#include "auction_def.h"
#include "money_def.h"
#include "t2m_message.h"
#include "db/ms_sql_stmt_list.h"
#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <set>
namespace {
using Bytes=std::vector<unsigned char>;
struct Pending {UINT32 role;INT64 price;UINT32 quantity{};bool paid{};};
std::unordered_map<UINT32,Pending> pending;
std::set<UINT32> currentConsignRoles;
UINT32 Units(const Auction* a){return a->m_pItemData->m_byDurType==DURTYPE_STACK?UINT32(a->m_iteminfo.m_nCurDur):1;}
bool PlainStack(const Auction* a){
 if(!a||a->m_pItemData->m_byDurType!=DURTYPE_STACK||a->m_iteminfo.m_nCurDur<=0||a->m_iteminfo.m_byBindType)return false;
 ItemInfo expected;expected.m_llGuid=a->m_iteminfo.m_llGuid;expected.m_nTemplateID=a->m_iteminfo.m_nTemplateID;expected.m_byConSlot=a->m_iteminfo.m_byConSlot;expected.m_byItemSlot=a->m_iteminfo.m_byItemSlot;expected.m_nCurDur=a->m_iteminfo.m_nCurDur;expected.m_nMaxDur=a->m_iteminfo.m_nMaxDur;
 return std::memcmp(&expected,&a->m_iteminfo,sizeof(expected))==0;
}
UINT32 Read(const unsigned char* p,unsigned count){UINT32 v=0;for(unsigned i=0;i<count;++i)v|=UINT32(p[i])<<(8*i);return v;}
void Put(Bytes& p,UINT64 v,unsigned count){for(unsigned i=0;i<count;++i)p.push_back(static_cast<unsigned char>(v>>(8*i)));}
void Send(UINT32 session,UINT16 message,const Bytes& body){CMessageHandler::GetInstance().DoWsCommerceSend(session,message,reinterpret_cast<const char*>(body.data()),UINT32(body.size()));}
bool Category(const ITEM_DATA* item,int category){
 if(!category)return true;const auto sub=item->m_bySubType;bool weapon=sub==ITEMSUBTYPE_EQUIP_WEAPON;
 bool armor=sub==ITEMSUBTYPE_EQUIP_HAT||sub==ITEMSUBTYPE_EQUIP_CHEST_ARMOR||sub==ITEMSUBTYPE_EQUIP_SHOULDER_ARMOR||sub==ITEMSUBTYPE_EQUIP_WRIST_ARMOR||sub==ITEMSUBTYPE_EQUIP_BELT||sub==ITEMSUBTYPE_EQUIP_SHOES||sub==ITEMSUBTYPE_EQUIP_CLOAK;
 bool jewelry=item->m_byType==ITEMTYPE_EQUIP&&!weapon&&!armor;bool usable=item->m_byType==ITEMTYPE_USABLE;
 return category==1?weapon:category==2?armor:category==3?jewelry:category==4?usable:category==5?(!weapon&&!armor&&!jewelry&&!usable):false;
}
bool HasMail(MS_ROLE_DATA* role,const char* subject){for(auto* node=role->lstMails.Head().pNext;node!=&role->lstMails.Rear();node=node->pNext)if(cqyh::system_mail::SameSubject(static_cast<MailInfo*>(node)->szMailSubject,subject))return true;return false;}
}
namespace WsGmm {
bool Is(const Auction* order){return order&&WsGmmContract::IsChannel(order->m_byOpen);}
bool Reserved(UINT32 order){return pending.find(order)!=pending.end();}
void Notify(UINT32 session,unsigned char action){Bytes b(12,0);b[0]=action;b[1]=50;Send(session,514,b);}
void NotifyOrder(UINT32 session,const Auction* order,unsigned char action){if(Is(order)){Notify(session,action);auto* role=COnlineRoleDataMgr::GetInstance().FindOnlineRoleByRoleID(order->m_dwSellerRoleID);if(role&&currentConsignRoles.count(role->pRoleData->dwRoleID)){List(role,2);History(role);}}}
void SuppressOrNotifyFinished(UINT32 session,UINT32 order){if(Is(CAuctionMgr::GetInstance().GetAuction(order)))return;}
void List(MS_ONLINE_ROLE_DATA* player,unsigned char kind,int filter){
 if(!player||!player->pRoleData)return;std::vector<Auction*> all;CAuctionMgr::GetInstance().GetGmmAuctions(all);
 std::sort(all.begin(),all.end(),[](const Auction* a,const Auction* b){return a->m_dwAuctionID>b->m_dwAuctionID;});Bytes body{kind,0};
 for(auto* a:all){if(body[1]==255)break;if(!Is(a)||a->m_byGroupID!=player->pRoleData->byGroup||a->m_byAuctionStatus!=easEffective||a->m_dwFinishTime<=CManageServer::GetInstance().GetGameTime()||Reserved(a->m_dwAuctionID))continue;
  if(kind==2&&a->m_dwSellerRoleID!=player->pRoleData->dwRoleID)continue;if(kind==1&&!Category(a->m_pItemData,filter))continue;if(kind==3&&a->m_iteminfo.m_nTemplateID!=filter)continue;
  char item[256]{};auto length=a->m_iteminfo.Save(item);if(!length||length>BUFFER_ATTACH_LEN)continue;
  const auto units=Units(a);if(!units)continue;const bool current=currentConsignRoles.count(player->pRoleData->dwRoleID)!=0;
  if(current&&a->m_llBuyoutPrice%units)continue; // Never round a legacy total into an incorrect unit quote.
  Put(body,a->m_dwAuctionID,8);Put(body,a->m_dwSellerRoleID,4);Put(body,0,4);Put(body,a->m_dwStartTime,4);Put(body,0,4);Put(body,a->m_dwFinishTime,4);Put(body,current?a->m_llBuyoutPrice/units:a->m_llBuyoutPrice,4);Put(body,250,4);body.insert(body.end(),item,item+length);++body[1];
 }
 Send(player->dwCliSessionID,677,body);
}
void History(MS_ONLINE_ROLE_DATA* player){
 if(!player||!player->pRoleData)return;auto& mgr=CAuctionMgr::GetInstance();std::vector<Auction*> all;
 const UINT32 role=player->pRoleData->dwRoleID;for(auto* a:mgr.GetBoughtAuctions(role))all.push_back(a);for(auto* a:mgr.GetSoldAuctions(role))all.push_back(a);for(auto* a:mgr.GetSellingAuctions(role))all.push_back(a);
 std::sort(all.begin(),all.end(),[](const Auction* a,const Auction* b){return a->m_dwFinishTime!=b->m_dwFinishTime?a->m_dwFinishTime>b->m_dwFinishTime:a->m_dwAuctionID>b->m_dwAuctionID;});
 std::set<UINT32> seen;Bytes body{4,0};for(auto* a:all){
  if(body[1]==255)break;if(!Is(a)||a->m_byGroupID!=player->pRoleData->byGroup||
   (a->m_byAuctionStatus!=easFinished&&a->m_byAuctionStatus!=easEffective&&a->m_byAuctionStatus!=easCanceled&&a->m_byAuctionStatus!=easExpired)||!seen.insert(a->m_dwAuctionID).second)continue;
  char item[256]{};auto length=a->m_iteminfo.Save(item);if(!length||length>BUFFER_ATTACH_LEN)continue;
  Put(body,a->m_dwAuctionID,8);Put(body,a->m_dwSellerRoleID,4);Put(body,a->m_dwBuyerRoleID,4);Put(body,a->m_dwStartTime,4);Put(body,0,4);Put(body,a->m_dwFinishTime,4);Put(body,a->m_llPrice,4);Put(body,WsGmmContract::SaleTaxPer10000,4);body.insert(body.end(),item,item+length);++body[1];
 }Send(player->dwCliSessionID,677,body);
}
bool CompletePurchase(UINT32 roleID,UINT32 orderID,INT32 result,INT64 amount){
 auto* order=CAuctionMgr::GetInstance().GetAuction(orderID);if(!Is(order))return false;auto it=pending.find(orderID);
 if(it==pending.end()||it->second.role!=roleID||it->second.price!=amount){WRN("GMM ignored unmatched purchase callback order=%u role=%u",orderID,roleID);return true;}
 auto* role=CRoleDataMgr::GetInstance().FindRole(roleID);auto* online=COnlineRoleDataMgr::GetInstance().FindOnlineRoleByRoleID(roleID);if(!role)return true;
 if(result!=errSuccess){pending.erase(it);role->eAuctionQueryStatus=MS_ROLE_DATA::eqsFree;if(online)CMessageHandler::GetInstance().DoErrorNotify(online->dwCliSessionID,result,0,0);return true;}
 if(it->second.quantity&&it->second.quantity<Units(order)){
  it->second.paid=true;const int split=CAuctionMgr::GetInstance().SplitGmmSale(order,roleID,it->second.quantity,amount);
  if(split!=errSuccess){WRN("GMM paid partial retained for retry order=%u buyer=%u amount=%lld",orderID,roleID,amount);if(online)CMessageHandler::GetInstance().DoErrorNotify(online->dwCliSessionID,errAuctionQuerying,0,0);return true;}
  pending.erase(it);role->eAuctionQueryStatus=MS_ROLE_DATA::eqsFree;
  if(online){Notify(online->dwCliSessionID,3);List(online,1);History(online);}return true;
 }
 pending.erase(it);role->eAuctionQueryStatus=MS_ROLE_DATA::eqsFree;
 auto status=CAuctionMgr::GetInstance().BidItem(role,orderID,amount);
 if(status!=errSuccess&&order->m_byAuctionStatus==easEffective){char subject[64];snprintf(subject,sizeof(subject),"GMM refund #%u",orderID);if(!HasMail(role,subject))CMailMgr::GetInstance().SendSystemMailWithSimpleAttach(role,subject,"GMM order could not be completed; full ingot payment returned.",MONEYTYPE_04,INT32(amount));}
 if(online){if(status==errSuccess&&order->m_byAuctionStatus==easFinished){Notify(online->dwCliSessionID,3);List(online,1);}else CMessageHandler::GetInstance().DoErrorNotify(online->dwCliSessionID,errAuctionQuerying,0,0);}
 return true;
}
bool RetryPaid(UINT32 order){auto it=pending.find(order);if(it==pending.end()||!it->second.paid)return false;const auto value=it->second;return CompletePurchase(value.role,order,errSuccess,value.price);}
}
BOOL CMessageHandler::DoWsCommerceSend(UINT32 session,UINT16 clientMessage,const char* data,UINT32 length){
 if(length>MAX_MESSAGE_SIZE-sizeof(ExternalMessage::WS_COMMERCE_MESSAGE))return FALSE;
 auto size=UINT32(sizeof(ExternalMessage::WS_COMMERCE_MESSAGE)+length);auto* p=reinterpret_cast<ExternalMessage::WS_COMMERCE_MESSAGE*>(m_pPacketAllocator->Alloc(size));if(!p)return FALSE;
 p->wMsg=ExternalMessage::ws_commerce_message;p->wSize=UINT16(size);p->wClientMessage=clientMessage;if(length)memcpy(p->acData,data,length);return _SendClient(session,reinterpret_cast<PACKET_BUFFER*>(p),size);
}
#include "guild/ws_guild_services.inc"
void CMessageHandler::OnClientWsCommerce(PACKET_BUFFER* packet,UINT32 size,MS_ONLINE_ROLE_DATA* online){
 // OnGTClientMsg advances packet past T2M_CLIENT_MSG but passes the full
 // internal frame size. Validate this envelope against its payload size.
 if(size<sizeof(InternalMessage::T2M_CLIENT_MSG))return;
 size-=sizeof(InternalMessage::T2M_CLIENT_MSG);
 if(!online||!online->pRoleData||size<sizeof(ExternalMessage::WS_COMMERCE_MESSAGE))return;
 const auto* msg=reinterpret_cast<const ExternalMessage::WS_COMMERCE_MESSAGE*>(packet);if(msg->wSize!=size)return;const auto* p=reinterpret_cast<const unsigned char*>(msg->acData);auto count=size-sizeof(*msg);auto* role=online->pRoleData;INT32 error=errSuccess;
 if(WsGuildServices::Handle(msg->wClientMessage,p,count,online))return;
 auto command=msg->wClientMessage;const bool current=command>=1614&&command<=1621;
 if(current){currentConsignRoles.insert(role->dwRoleID);if(command==1620||command==1621){if(count){DoErrorNotify(online->dwCliSessionID,errItemUnknown,0,0);return;}if(command==1620)WsGmm::List(online,2);else WsGmm::History(online);return;} // 620 requests active own consignments; 621 requests real transaction history.
  command=command==1614?615:command==1615?616:command==1617?618:command==1618?619:command==1619?620:command==1621?621:0;
 }
 switch(command){
 case 614:{if(count!=1||(p[0]!=1&&p[0]!=2)){error=errItemUnknown;break;}Bytes b(66,0);b[0]=p[0]==1?2:5;auto len=strnlen(role->szUserName,USER_NAME_LEN);std::copy_n(role->szUserName,(std::min)(len,std::size_t(64)),b.begin()+1);Send(online->dwCliSessionID,676,b);break;}
 case 615:if(count!=4||Read(p,4)>5){error=errItemUnknown;break;}WsGmm::List(online,1,Read(p,4));break;
 case 616:if(count!=4||Read(p,4)>0x7fffffffu){error=errItemUnknown;break;}WsGmm::List(online,3,Read(p,4));break;
 case 621:if(count){error=errItemUnknown;break;}WsGmm::List(online,2);break;
 case 618:{
  if(count!=7||(p[0]!=CONSLOT_DEFAULT&&p[0]!=CONSLOT_BANK&&p[0]!=CONSLOT_RESOURCE)||p[2]<1||p[2]>3||Read(p+3,4)<1||Read(p+3,4)>2000000000){error=errItemUnknown;break;}
  if(role->byLevel<7){error=errRoleLowLevel;break;}if(role->eAuctionQueryStatus!=MS_ROLE_DATA::eqsFree){error=errAuctionQuerying;break;}
  unsigned own=0;for(auto* a:CAuctionMgr::GetInstance().GetSellingAuctions(role->dwRoleID))if(WsGmm::Is(a)&&a->m_byAuctionStatus==easEffective)++own;
  if(own>=5){error=errAuctionSellingFull;break;}auto price=INT64(Read(p+3,4));
  if(!DoGSAuctionSell(online->dwGSSessionID,role->dwRoleID,p[0],p[1],p[2]-1,current?WsGmmContract::CurrentChannelFlag:WsGmmContract::ChannelFlag,price,price,price)){error=errAuctionUnknown;break;}role->eAuctionQueryStatus=MS_ROLE_DATA::eqsGsAuctionSell;break;
 }
 case 619:{
  if(count!=8||Read(p+4,4)!=0){error=errItemUnknown;break;}auto id=Read(p,4);auto* a=CAuctionMgr::GetInstance().GetAuction(id);
  if(!WsGmm::Is(a)||a->m_byGroupID!=role->byGroup||a->m_dwSellerRoleID!=role->dwRoleID){error=errAuctionItemNotFound;break;}
  if(WsGmm::Reserved(id)){error=errAuctionQuerying;break;}error=CAuctionMgr::GetInstance().CancelItem(role,id);if(error==errSuccess){WsGmm::Notify(online->dwCliSessionID,2);if(current){WsGmm::List(online,2);WsGmm::History(online);}else WsGmm::List(online,2);}break;
 }
 case 620:{
  if(count!=(current?12u:8u)||Read(p+4,4)!=0){error=errItemUnknown;break;}auto id=Read(p,4);auto* a=CAuctionMgr::GetInstance().GetAuction(id);
  if(!WsGmm::Is(a)||a->m_byGroupID!=role->byGroup||a->m_byAuctionStatus!=easEffective||a->m_dwFinishTime<=CManageServer::GetInstance().GetGameTime()){error=errAuctionItemNotFound;break;}
  const UINT32 quantity=current?Read(p+8,4):Units(a),units=Units(a);
  if(!quantity||quantity>units||!units||(quantity<units&&!PlainStack(a))||(current&&a->m_llBuyoutPrice%units)){error=errItemCannotAuction;break;}
  const INT64 payment=current?(a->m_llBuyoutPrice/units)*quantity:a->m_llBuyoutPrice;
  if(a->m_dwSellerRoleID==role->dwRoleID){error=errAuctionSellerCannotBuy;break;}if(role->byLevel<7){error=errRoleLowLevel;break;}
  if(role->eAuctionQueryStatus!=MS_ROLE_DATA::eqsFree||WsGmm::Reserved(id)){error=errAuctionQuerying;break;}
  pending.emplace(id,Pending{role->dwRoleID,payment,current?quantity:0,false});
  if(!DoGSAuctionBuy(online->dwGSSessionID,role->dwRoleID,id,payment,payment,payment,UINT8(eabtBuyout|WsGmmContract::ChannelFlag))){pending.erase(id);error=errAuctionUnknown;break;}
  role->eAuctionQueryStatus=MS_ROLE_DATA::eqsGsAuctionBuy;break;
 }
 default:error=errItemUnknown;break;
 }
 if(error!=errSuccess)DoErrorNotify(online->dwCliSessionID,error,0,0);
}
void CAuctionMgr::GetGmmAuctions(std::vector<Auction*>& out){for(auto& entry:m_role_selling_auction_list)for(auto* a:entry.second)if(WsGmm::Is(a))out.push_back(a);}
INT32 CAuctionMgr::SplitGmmSale(Auction* original,UINT32 buyer,UINT32 quantity,INT64 paid){
 // The residual escrow retains its GUID. A plain unbound stack portion is a
 // simple mail attachment, whose real new GUID is allocated by GS at claim.
 // Historical suborders are never themselves instantiated as inventory items.
 if(!original||!PlainStack(original)||original->m_byAuctionStatus!=easEffective||!quantity||quantity>=Units(original)||paid<=0)return errAuctionUnknown;
 const UINT32 remain=Units(original)-quantity;
 if(original->m_llBuyoutPrice%Units(original)||original->m_llBuyoutPrice/Units(original)*quantity!=paid)return errAuctionUnknown;
 static std::unordered_map<UINT32,UINT32> splitChildren;
 auto& childID=splitChildren[original->m_dwAuctionID];Auction* child=childID?GetAuction(childID):nullptr;
 if(!child){childID=_GetAuctionID(original->m_byGroupID);if(!childID)return errAuctionUnknown;child=m_AuctionPool.New(childID);if(!child)return errAuctionUnknown;
  *child=*original;child->m_dwAuctionID=childID;child->m_dwBuyerRoleID=buyer;child->m_iteminfo.m_nCurDur=quantity;
  child->m_llPrice=child->m_llBuyoutPrice=paid;child->m_llDepositPrice=original->m_dwAuctionID;child->m_byOpen=WsGmmContract::PartialSaleChannelFlag;
  child->m_byAuctionStatus=WsGmmContract::PartialReservedStatus;child->m_dwFinishTime=CManageServer::GetInstance().GetGameTime();
 }
 if(child->m_dwBuyerRoleID!=buyer||child->m_iteminfo.m_nCurDur!=INT32(quantity)||child->m_llPrice!=paid)return errAuctionUnknown;
 auto& sql=CManageServer::GetInstance().GetSqlMgr();char item[256]{};const UINT32 bytes=child->m_iteminfo.Save(item);
 if(!bytes||bytes>BUFFER_ATTACH_LEN)return errItemCannotAuction;
 if(!sql.SyncExecSqlStmt(msqlReserveGmmSplit,nullptr,nullptr,"ucudududlllududucucbs",child->m_byGroupID,childID,child->m_dwSellerRoleID,buyer,paid,paid,child->m_llDepositPrice,child->m_dwStartTime,child->m_dwFinishTime,child->m_byOpen,child->m_byAuctionStatus,item,bytes,""))return errAuctionUnknown;
 ItemInfo remainder=original->m_iteminfo;remainder.m_nCurDur=remain;const UINT32 remainderBytes=remainder.Save(item);const INT64 remainderPrice=original->m_llBuyoutPrice-paid;
 if(!sql.SyncExecSqlStmt(msqlCommitGmmSplit,nullptr,nullptr,"udbllucud",childID,item,remainderBytes,remainderPrice,remainderPrice,UINT8(easWaitForPayment),original->m_dwAuctionID))return errAuctionUnknown;
 bool committed=false;
 if(!sql.SyncExecSqlStmtOwned(msqlSelectGmmSplitState,[&](std::list<void*>& rows,void*)->BOOL{
  if(rows.size()!=1)return FALSE;UINT8 state=0;INT64 price=0;const auto* p=static_cast<const unsigned char*>(rows.front());std::memcpy(&state,p,1);std::memcpy(&price,p+1,8);
  committed=state==easWaitForPayment&&price==remainderPrice;return committed?TRUE:FALSE;
 },"udud",childID,original->m_dwAuctionID)||!committed)return errAuctionUnknown;
 original->m_iteminfo=remainder;original->m_llPrice=original->m_llBuyoutPrice=remainderPrice;
 child->m_byAuctionStatus=easWaitForPayment;m_role_selling_auction_list[child->m_dwSellerRoleID].push_back(child);m_role_buying_auction_list[buyer].push_back(child);splitChildren.erase(original->m_dwAuctionID);
 // Once committed, a transient mail failure is retried by the normal auction
 // loop. It is not refunded while the purchased quantity is already escrowed.
 PaidGmmMoney(child);INF("GMM partial committed parent=%u sale=%u buyer=%u quantity=%u remaining=%u price=%lld",original->m_dwAuctionID,childID,buyer,quantity,remain,paid);
 return errSuccess;
}
INT32 CAuctionMgr::PaidGmmMoney(Auction* a){
 const bool partial=a&&a->m_byOpen==WsGmmContract::PartialSaleChannelFlag;
 if(!WsGmm::Is(a)||!a->m_dwBuyerRoleID||(a->m_byAuctionStatus!=easWaitForPayment&&a->m_byAuctionStatus!=(partial?WsGmmContract::PartialItemDeliveredStatus:WsGmmContract::ItemDeliveredStatus)))return errAuctionUnknown;
 auto* buyer=CRoleDataMgr::GetInstance().FindRole(a->m_dwBuyerRoleID);auto* seller=CRoleDataMgr::GetInstance().FindRole(a->m_dwSellerRoleID);if(!buyer||!seller)return errAuctionUnknown;
 char subject[64];char item[256]{};auto length=a->m_iteminfo.Save(item);if(!length||length>BUFFER_ATTACH_LEN)return errItemCannotAuction;
 if(a->m_byAuctionStatus==easWaitForPayment){snprintf(subject,sizeof(subject),"GMM item #%u",a->m_dwAuctionID);if(!HasMail(buyer,subject)){
  const bool sent=partial?CMailMgr::GetInstance().SendSystemMailWithSimpleAttach(buyer,subject,"GMM purchase completed. Claim the original item attachment.",a->m_iteminfo.m_nTemplateID,a->m_iteminfo.m_nCurDur):CMailMgr::GetInstance().SendSystemMailWithBufferAttach(buyer,subject,"GMM purchase completed. Claim the original item attachment.",item,length);
  if(!sent)return errAuctionUnknown;
 }_UpDateAuction(a,partial?WsGmmContract::PartialItemDeliveredStatus:WsGmmContract::ItemDeliveredStatus);}
 const INT64 net=(std::max)(INT64(1),a->m_llPrice*9500/10000);snprintf(subject,sizeof(subject),"GMM proceeds #%u",a->m_dwAuctionID);
 if(!HasMail(seller,subject)&&!CMailMgr::GetInstance().SendSystemMailWithSimpleAttach(seller,subject,"GMM sale completed. Proceeds include the5% transaction fee deduction.",MONEYTYPE_04,INT32(net)))return errAuctionUnknown;
 m_role_selling_auction_list[a->m_dwSellerRoleID].remove(a);_AddSoldAuction(a->m_dwSellerRoleID,a);m_role_buying_auction_list[a->m_dwBuyerRoleID].remove(a);_AddBoughtAuction(a->m_dwBuyerRoleID,a);_UpDateAuction(a,easFinished);
 INF("GMM settled order=%u buyer=%u seller=%u price=%lld net=%lld tax=%lld",a->m_dwAuctionID,a->m_dwBuyerRoleID,a->m_dwSellerRoleID,a->m_llPrice,net,a->m_llPrice-net);return errSuccess;
}
