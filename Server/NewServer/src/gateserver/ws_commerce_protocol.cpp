#include <Windows.h>
#include "std_type.h"
#include "g2c_message.h"
#include "c2g_message.h"
#include "c2m_message.h"
#include "m2c_message.h"
#include "ws_commerce_message.h"
#include "ws_commerce_protocol.h"
#include "ws_equipment_slots.h"
#include "ws_mall_class_policy.h"
#include "zlib.h"
#include <algorithm>
#include <cstring>
#include <cstdio>
namespace cqyh::ws { namespace {
using Bytes=std::vector<std::uint8_t>;
std::uint32_t Read(std::span<const std::uint8_t> p,std::size_t at,unsigned n){std::uint32_t v=0;for(unsigned i=0;i<n;++i)v|=std::uint32_t(p[at+i])<<(8*i);return v;}
void Put(Bytes& p,std::size_t at,std::uint32_t v,unsigned n){for(unsigned i=0;i<n;++i)p[at+i]=std::uint8_t(v>>(8*i));}
Result Bad(){return {Status::Malformed,{}};} Result No(){return {Status::Unsupported,{}};}
Result Remap(std::span<const std::uint8_t> p,std::uint16_t id){Bytes b(p.begin(),p.end());Put(b,0,id,2);return {Status::Ok,std::move(b)};}
}
Result DecodeCommerceInbound(std::span<const std::uint8_t> p){
 if(p.size()<2)return Bad();using namespace ExternalMessage;
 switch(Read(p,0,2)){
 case 908: {
  static_assert(908<ExternalMessage::max_message_count,"Consignment carrier must pass native transport dispatch");
  if(p.size()<6||Read(p,2,2)!=p.size())return Bad();
  const auto current=Read(p,4,2);const auto count=p.size()-4;
  const auto expected=current==614||current==615?6:current==617?9:current==618?10:current==619?14:current==620||current==621?2:0;
  if(!expected||count!=expected)return Bad();
  Bytes b(p.size(),0);Put(b,0,ws_commerce_message,2);Put(b,2,std::uint32_t(b.size()),2);Put(b,4,current+1000,2);
  std::copy(p.begin()+6,p.end(),b.begin()+6);return {Status::Ok,std::move(b)};
 }
 case 1022: {
  if(p.size()<5||Read(p,2,2)!=p.size())return Bad();
  const auto action=p[4];
  const auto native=action==1?c2m_exchange_add_order:action==2?c2m_exchange_cancel_order:action==3?c2m_exchange_list_prices:action==4?c2m_exchange_list_my_orders:action==5?c2m_exchange_list_my_logs:0;
  const size_t required=action==1?18:action==2?13:5;
  if(!native||p.size()!=required)return Bad();
  if(action==1&&(p[5]<1||p[5]>2||Read(p,6,4)!=1||!Read(p,10,4)||Read(p,10,4)>2000000000||!Read(p,14,4)||Read(p,14,4)>200000))return Bad();
  Bytes b(p.size()-3,0);Put(b,0,native,2);std::copy(p.begin()+5,p.end(),b.begin()+2);return {Status::Ok,std::move(b)};
 }

 case 103:if(p.size()!=2)return Bad();return Remap(p,c2g_open_stall);
 case 104:if(p.size()!=2)return Bad();return Remap(p,c2g_close_stall);
 case 105:if(p.size()!=2)return Bad();return Remap(p,c2g_real_open_stall);
 case 106:if(p.size()!=2)return Bad();return Remap(p,c2g_real_close_stall);
 case 107:{
  if(p.size()!=11||p[3]>=CONSLOT_COUNT||Read(p,5,2)==0||Read(p,5,2)>32767||Read(p,7,4)>2000000000)return Bad();
  auto r=Remap(p,c2g_add_stall_item);EquipmentSlotToNative(r.bytes[3],r.bytes[4]);return r;
 }
 case 108:if(p.size()!=3)return Bad();return Remap(p,c2g_remove_stall_item);
 case 109:{
  if(p.size()!=35)return Bad();auto end=std::find(p.begin()+2,p.end(),0);if(end==p.end()||std::size_t(end-(p.begin()+2))>=STALL_NAME_LEN)return Bad();
  Bytes b(sizeof(C2G_CHANGE_STALL_NAME),0);Put(b,0,c2g_change_stall_name,2);std::copy(p.begin()+2,end,b.begin()+2);return {Status::Ok,std::move(b)};
 }
 case 110:if(p.size()!=3)return Bad();return Remap(p,c2g_upgrade_stall);
 case 111:if(p.size()!=6)return Bad();return Remap(p,c2g_view_stall_item);
 case 112:if(p.size()!=17||Read(p,7,2)==0||Read(p,7,2)>32767)return Bad();return Remap(p,c2g_buy_stall_item);
 case 548:if(p.size()!=2)return Bad();return Remap(p,c2m_mail_list_recv);
 case 549:case 550:case 551:{if(p.size()!=14||!Read(p,6,4))return Bad();Bytes b(6,0);Put(b,0,Read(p,0,2)==549?c2m_mail_read:Read(p,0,2)==550?c2m_mail_delete:c2m_mail_get_attach,2);Put(b,2,Read(p,6,4),4);return {Status::Ok,std::move(b)};}
 case 614:case 615:case 616:case 618:case 619:case 620:case 621:{
  const auto id=Read(p,0,2);const auto size=id==614?3:id==615||id==616?6:id==618?9:id==621?2:10;if(p.size()!=size)return Bad();
  Bytes b(p.size()+4,0);Put(b,0,ws_commerce_message,2);Put(b,2,std::uint32_t(b.size()),2);Put(b,4,id,2);std::copy(p.begin()+2,p.end(),b.begin()+6);return {Status::Ok,std::move(b)};
 }
 case 598:if(p.size()!=2)return Bad();return Remap(p,c2m_check_real_money);
 case 599:{if(p.size()!=6)return Bad();auto r=Remap(p,c2m_check_real_money_shop_data);Put(r.bytes,2,0,4);return r;}
 case 600:{
  if(p.size()!=42||Read(p,2,4)==0||Read(p,2,4)>0x7fffffff||Read(p,6,4)==0||Read(p,6,4)>1000)return Bad();
  Bytes b(sizeof(C2M_REAL_MONEY_BUY),0);Put(b,0,c2m_real_money_buy,2);std::copy_n(p.begin()+2,8,b.begin()+2);return {Status::Ok,std::move(b)};
 }
 case 602:if(p.size()!=2)return Bad();return Remap(p,c2m_real_money_shop_log);
 case 603:if(p.size()!=2)return Bad();return Remap(p,c2m_sale_info);
 default:return No();
 }
}
Result EncodeCommerceOutbound(std::span<const std::uint8_t> p,const CommerceSettings& settings){
 if(p.size()<2)return Bad();using namespace ExternalMessage;auto id=Read(p,0,2);
 switch(id){
 case m2c_exchange_add_order:case m2c_exchange_cancel_order:case m2c_exchange_list_prices:case m2c_exchange_list_my_orders:case m2c_exchange_list_my_logs:{
  Bytes body;unsigned action=0;
  if(id==m2c_exchange_add_order){if(p.size()!=28)return Bad();action=1;body.assign(p.begin()+2,p.end());}
  else if(id==m2c_exchange_cancel_order){if(p.size()!=10)return Bad();action=2;body.assign(p.begin()+2,p.end());}
  else if(id==m2c_exchange_list_prices){if(p.size()<6||Read(p,2,2)!=p.size()||p[4]>5||p[5]>5||p.size()!=6+size_t(p[4]+p[5])*8)return Bad();action=3;body.assign(p.begin()+4,p.end());}
  else if(id==m2c_exchange_list_my_orders){if(p.size()<7||Read(p,2,2)!=p.size()||p.size()!=7+size_t(p[6])*26)return Bad();action=4;body.push_back(p[6]);body.insert(body.end(),p.begin()+7,p.end());}
  else {if(p.size()<8||Read(p,2,2)!=p.size()||Read(p,4,4)>1000||p.size()!=8+size_t(Read(p,4,4))*13)return Bad();action=5;body.assign(p.begin()+4,p.end());}
  Bytes b(5+body.size(),0);Put(b,0,1022,2);Put(b,2,unsigned(b.size()),2);b[4]=static_cast<unsigned char>(action);std::copy(body.begin(),body.end(),b.begin()+5);return {Status::Ok,std::move(b)};
 }

 case ws_commerce_message:{
  if(p.size()<sizeof(WS_COMMERCE_MESSAGE)||Read(p,2,2)!=p.size())return Bad();const auto target=Read(p,4,2);
  if(target==677){if(p.size()<8||!settings.encodeItemRecord)return Bad();Bytes b{0,0,0,0,p[6],p[7]};Put(b,0,677,2);std::size_t at=8;
   for(unsigned i=0;i<p[7];++i){if(p.size()-at<36)return Bad();b.insert(b.end(),p.begin()+at,p.begin()+at+36);at+=36;std::size_t used=0;auto r=settings.encodeItemRecord(p.subspan(at),used);if(r.status!=Status::Ok)return r;if(!used||used>p.size()-at)return Bad();at+=used;b.insert(b.end(),r.bytes.begin(),r.bytes.end());}
   if(at!=p.size()||b.size()>65535)return Bad();Put(b,2,std::uint32_t(b.size()),2);return {Status::Ok,std::move(b)};
  }
  const auto body=p.size()-6;if((target==514&&body!=12)||(target==657&&body!=4)||(target==659&&body!=8)||(target==676&&body!=66))return Bad();
  if(target!=514&&target!=657&&target!=659&&target!=676)return No();Bytes b(2+body,0);Put(b,0,target,2);std::copy(p.begin()+6,p.end(),b.begin()+2);return {Status::Ok,std::move(b)};
 }
 case m2c_mail_list_recv:{
  if(p.size()<sizeof(M2C_MAIL_LIST_RECV)||Read(p,2,2)!=p.size())return Bad();auto count=Read(p,4,2);if(p.size()!=sizeof(M2C_MAIL_LIST_RECV)+std::size_t(count)*sizeof(BriefMailInfo)||count>(65535-6)/108)return Bad();Bytes b(6+std::size_t(count)*108,0);Put(b,0,575,2);Put(b,2,std::uint32_t(b.size()),2);Put(b,4,count,2);
  for(std::size_t i=0;i<count;++i){BriefMailInfo v{};std::memcpy(&v,p.data()+6+i*sizeof(v),sizeof(v));auto at=6+i*108;Put(b,at,v.dwMailID,4);Put(b,at+8,v.dwMailTime,4);b[at+12]=v.byMailType;b[at+13]=v.byNew;b[at+14]=v.byAttachment;std::memcpy(b.data()+at+15,v.szSenderRoleName,(std::min)(std::size_t(ROLE_NAME_LEN),std::size_t(31)));std::memcpy(b.data()+at+47,v.szMailSubject,(std::min)(std::size_t(MAIL_SUBJECT_LEN),std::size_t(60)));}
  return {Status::Ok,std::move(b)};
 }
 case m2c_mail_read:{
  if(p.size()!=sizeof(M2C_MAIL_READ))return Bad();M2C_MAIL_READ v{};std::memcpy(&v,p.data(),sizeof(v));Bytes b(674,0);Put(b,0,576,2);Put(b,6,v.dwMailTime,4);b[10]=v.byMailType;Put(b,11,std::uint32_t(v.nAttachmentItemID),4);Put(b,15,std::uint32_t(v.nAttachmentItemCount),4);std::memcpy(b.data()+19,v.szSenderRoleName,(std::min)(std::size_t(ROLE_NAME_LEN),std::size_t(31)));std::memcpy(b.data()+51,v.szMailSubject,(std::min)(std::size_t(MAIL_SUBJECT_LEN),std::size_t(60)));std::memcpy(b.data()+112,v.szMailContent,(std::min)(std::size_t(MAIL_CONTENT_LEN),std::size_t(553)));// Money is stored in hundredths, while WS renders the attachment as whole yuanbao.
  // Leave the actual attachment untouched. Preserve a positive icon for sub-unit credits.
  if(v.nAttachmentItemID==MONEYTYPE_04 && v.nAttachmentItemCount>0){
      const int cents=v.nAttachmentItemCount;
      Put(b,15,(std::max)(1,cents/100),4);
      char amount[128]{};
      snprintf(amount,sizeof(amount),reinterpret_cast<const char*>(u8"实际到账 %d.%02d 元宝，余额达到上限时请先消费再领取。\n"),cents/100,cents%100);
      auto len=std::strlen(amount);
      auto body=strnlen(reinterpret_cast<const char*>(b.data()+112),553);
      if(len+body<=553){
          std::memmove(b.data()+112+len,b.data()+112,body+1);
          std::memcpy(b.data()+112,amount,len);
      }
  }
  Put(b,666,v.dwMailID,4);return {Status::Ok,std::move(b)};
 }
 case m2c_mail_new_count:if(p.size()!=sizeof(M2C_MAIL_NEW_COUNT))return Bad();return Remap(p,578);
 case m2c_mail_delete_success:case m2c_mail_get_attach_success:{if(p.size()!=6)return Bad();Bytes b(14,0);Put(b,0,id==m2c_mail_delete_success?577:579,2);Put(b,6,Read(p,2,4),4);return {Status::Ok,std::move(b)};}
 case g2c_sync_stall:if(p.size()!=sizeof(G2C_SYNC_STALL))return Bad();return Remap(p,23);
 case g2c_stall_state_change:if(p.size()!=sizeof(G2C_STALL_STATE_CHANGE))return Bad();return Remap(p,156);
 case g2c_add_stall_item:{if(p.size()!=sizeof(G2C_ADD_STALL_ITEM))return Bad();auto r=Remap(p,157);EquipmentSlotToWs(r.bytes[3],r.bytes[4]);return r;}
 case g2c_remove_stall_item:if(p.size()!=sizeof(G2C_REMOVE_STALL_ITEM))return Bad();return Remap(p,158);
 case g2c_change_stall_name:{
  if(p.size()!=sizeof(G2C_CHANGE_STALL_NAME))return Bad();Bytes b(39,0);Put(b,0,159,2);std::copy_n(p.begin()+2,4,b.begin()+2);std::copy_n(p.begin()+6,STALL_NAME_LEN,b.begin()+6);return {Status::Ok,std::move(b)};
 }
 case g2c_change_stall_level:if(p.size()!=sizeof(G2C_CHANGE_STALL_LEVEL))return Bad();return Remap(p,160);
 case g2c_buy_stall_item:if(p.size()!=sizeof(G2C_BUY_STALL_ITEM))return Bad();return Remap(p,162);
 case g2c_sold_stall_item:if(p.size()!=sizeof(G2C_SOLD_STALL_ITEM))return Bad();return Remap(p,163);
 case g2c_view_stall_item:{
  constexpr auto prefix=sizeof(G2C_VIEW_STALL_ITEM);if(p.size()<prefix||Read(p,2,2)!=p.size()||!settings.encodeItemRecord)return Bad();
  Bytes b(p.begin(),p.begin()+prefix);Put(b,0,161,2);std::size_t at=prefix;
  for(unsigned i=0;i<p[8];++i){if(p.size()-at<sizeof(STALL_ITEM_INFO))return Bad();b.insert(b.end(),p.begin()+at,p.begin()+at+sizeof(STALL_ITEM_INFO));at+=sizeof(STALL_ITEM_INFO);std::size_t used=0;auto r=settings.encodeItemRecord(p.subspan(at),used);if(r.status!=Status::Ok)return r;if(!used||used>p.size()-at)return Bad();at+=used;b.insert(b.end(),r.bytes.begin(),r.bytes.end());}
  if(at!=p.size()||b.size()>65535)return Bad();Put(b,2,std::uint32_t(b.size()),2);return {Status::Ok,std::move(b)};
 }
 case m2c_sync_real_money:if(p.size()!=sizeof(M2C_SYNC_REAL_MONEY))return Bad();return Remap(p,657);
 case m2c_sync_real_money_shop_data:{
  constexpr std::size_t prefix=sizeof(M2C_SYNC_REAL_MONEY_SHOP_DATA),row=sizeof(REAL_MONEY_ITEM_INFO);
  if(p.size()<prefix||Read(p,2,2)!=p.size())return Bad();auto count=Read(p,8,4);if(p.size()!=prefix+std::size_t(count)*row)return Bad();
  if(!count)return Remap(p,658);
  // The WS/C#658 catalogue is uncompressed67-byte rows, not the native20-byte schema.
  if(count>(65535-prefix)/67)return Bad();Bytes b(prefix+std::size_t(count)*67,0);Put(b,0,658,2);Put(b,2,std::uint32_t(b.size()),2);Put(b,8,count,4);
  for(std::size_t i=0;i<count;++i){auto at=prefix+i*row,to=prefix+i*67;auto quantity=Read(p,at+4,2),hot=Read(p,at+16,4);if(!quantity||quantity>32767||hot>255)return Bad();
   Put(b,to,Read(p,at,4),4);Put(b,to+4,quantity,4);b[to+8]=p[at+6];b[to+9]=p[at+7];b[to+10]=static_cast<std::uint8_t>(mall::ItemClassMask(Read(p,at,4)));Put(b,to+11,Read(p,at+12,4),4);Put(b,to+15,Read(p,at+8,4),4);b[to+31]=std::uint8_t(hot);
  }
  auto crc=std::uint32_t(crc32(0,b.data()+prefix,uInt(b.size()-prefix)));Put(b,4,crc?crc:1,4);return {Status::Ok,std::move(b)};
 }
 case m2c_real_money_shop_log:if(p.size()<sizeof(M2C_REAL_MONEY_SHOP_LOG)||Read(p,2,2)!=p.size())return Bad();return Remap(p,660);
 case m2c_sale_info:{
  constexpr auto header=sizeof(M2C_SALE_INFO);if(p.size()<header||Read(p,2,2)!=p.size())return Bad();const auto count=Read(p,4,4);
  if(count>1000||p.size()!=header+size_t(count)*sizeof(SALE_INFO))return Bad();Bytes b(8+size_t(count)*40,0);Put(b,0,661,2);Put(b,2,std::uint32_t(b.size()),2);Put(b,4,count,4);
  for(size_t i=0;i<count;++i){const auto from=header+i*sizeof(SALE_INFO),to=8+i*40;std::copy_n(p.begin()+from,8,b.begin()+to);std::copy_n(p.begin()+from+8,(std::min)(size_t(ROLE_NAME_LEN),size_t(31)),b.begin()+to+8);}
  return {Status::Ok,std::move(b)};
 }
 default:return No();
 }
}
}
