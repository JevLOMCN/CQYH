#include "ws_rune_transfer_quote.h"
#include "stdafx.h"
#include "ws_wushuang_runtime.h"
#include "ws_strengthen_runtime.h"
#include "ws_f12_settings.h"
#include "message_handler.h"
#include "role.h"
#include "item_bag.h"
#include "chat_def.h"
#include "ws_privilege_runtime.h"
#include "PrivilegeExpirySnapshot.h"
#include "ws_appearance_runtime.h"
#include "game_world.h"
#include "imessage_notifier.h"
#include <cstring>

namespace {
unsigned PrivilegeRead(const unsigned char* p,unsigned n){
 unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(p[i])<<(8*i);return v;
}
}

BOOL CCliMessageHandler::DoPrivilegeSync(CRole* role){
 if(!role)return FALSE;
 const auto now=CGameWorld::GetInstance().GetGameTime();
 role->GetWsPrivilege().State().ExpireIfNeeded(now);
 auto body=role->GetWsPrivilege().State().Describe(now);
 const UINT32 size=UINT32(body.size()+6);
 auto* p=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(size));
 if(!p)return FALSE;
 p[0]=255;p[1]=1; // 511 little-endian
 p[2]=static_cast<unsigned char>(size);p[3]=static_cast<unsigned char>(size>>8);
 p[4]=66;p[5]=1;  // 322 little-endian
 std::memcpy(p+6,body.data(),body.size());
 const BOOL sent=m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),size);
 if(!sent)return FALSE;
 const auto& s=role->GetWsPrivilege().State();
 const bool supreme=s.Active(now)&&s.Current()==cqyh::privilege::kSupremeType;
 const auto expiry=privilege_expiry::Encode(role->GetObjID(),now,supreme?7u:0u,supreme?s.Start():0u,supreme?s.Expire():0u,s.PreviousExpire());
 privilege_expiry::View checked;
 if(!privilege_expiry::Parse(expiry,checked))return FALSE;
 return DoWsAppearance(role,752,reinterpret_cast<const char*>(expiry.data()),UINT32(expiry.size()),FALSE);
}

BOOL CCliMessageHandler::DoWsBattleSync(CRole* role,bool enabled){
 if(!role)return FALSE;
 auto* p=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(10));if(!p)return FALSE;
 std::memset(p,0,10);p[0]=255;p[1]=1;p[2]=10;p[4]=114;p[5]=1;p[6]=enabled?1:0;
 return m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),10);
}

BOOL CCliMessageHandler::DoWsRuneNodes(CRole* role){
 if(!role)return FALSE;
 const int normal[]={12,13,14,15,16,19,20};
 const int advanced[]={268,269,270,271,272,275,276};
 for(int cls=0;cls<7;++cls)for(int type=0;type<2;++type){
  auto* p=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(10));if(!p)return FALSE;
  const unsigned value=static_cast<unsigned>((std::min)(65535,role->GetRuneRootCount(type==0?rrrNormal:rrrAdvanced,cls)));
  const unsigned flag=type?advanced[cls]:normal[cls];
  p[0]=255;p[1]=1;p[2]=10;p[3]=0;p[4]=41;p[5]=1;
  p[6]=static_cast<unsigned char>(value);p[7]=static_cast<unsigned char>(value>>8);p[8]=static_cast<unsigned char>(flag);p[9]=static_cast<unsigned char>(flag>>8);
  if(!m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),10))return FALSE;
 }
 return TRUE;
}

void CCliMessageHandler::OnWsPrivilege(CRole* role,const char* data){
 if(!role||!data)return;
 auto* p=reinterpret_cast<const unsigned char*>(data);
 const auto size=PrivilegeRead(p+2,2);
 if(size<6)return;
 const auto command=PrivilegeRead(p+4,2);
 if(command==906){
  const auto request=size>=8?PrivilegeRead(p+6,2):0;
  if(request==525 && size==8){cqyh::strengthen::Sync(role);return;}
  const int result=(request==371||request==373)?cqyh::strengthen::Handle(role,p+6,size-6):request==89&&size==26?role->GetItemBag()->WsYouShu(-1,p+6):request>=306&&request<=310?cqyh::wushuang::Handle(role,p+6,size-6):cqyh::appearance::Handle(role,p+6,size-6);
  if(result!=errSuccess)DoErrorCodeNotify(role,result,0,0);
  return;
 }
 if(command==176){
  if(size<21||p[6]>1)return;
  const auto count=PrivilegeRead(p+15,2),total=PrivilegeRead(p+7,4);
  if(!count||count>GUILD_MAX_MEMBER_COUNT||size!=17+count*4||!total||total>2000000000u||total%count)return;
  std::vector<UINT32> ids;ids.reserve(count);
  for(unsigned i=0;i<count;++i)ids.push_back(PrivilegeRead(p+17+i*4,4));
  const int result=role->GetItemBag()->WsGuildGift(ids,static_cast<INT32>(total));
  if(result!=errSuccess){
   const auto* reason=result==errItemNotEnoughMoneytype02?reinterpret_cast<const char*>(u8"金币不足，行会福利未发放，未扣除金币。"):
    result==errGuildTargetNotOnline?reinterpret_cast<const char*>(u8"选中成员中有离线或暂不可领取的成员，未扣除金币。"):
    result==errItemTotalMoneyExceeded?reinterpret_cast<const char*>(u8"收款成员的金币容量不足，未扣除金币。"):
    reinterpret_cast<const char*>(u8"发放条件不满足，请检查成员名单及交易状态，未扣除金币。");
   DoChatMessage(role->GetSessionID(),"",0,role->GetObjID(),cltTvShow,reason,static_cast<INT32>(std::strlen(reason)+1));
   DoErrorCodeNotify(role,result,0,0);return;
  }
  const auto* text=reinterpret_cast<const char*>(u8"行会福利发放成功，金币已到账。");
  DoChatMessage(role->GetSessionID(),"",0,role->GetObjID(),cltTvShow,text,static_cast<INT32>(std::strlen(text)+1));
  return;
 }
 // Gate emits a six-byte F12 apply. Rune confirmation shares 915
 // but has an additional slot byte; dispatch by both opcode and size.
 if(command==cqyh::f12::swven::ApplySettings && size==6){
  role->GetWsPrivilege().ConfigureBattle(role,p+4,2);
  return;
 }
 if(command==914||command==915){
  const bool confirm=command==915;if(size!=(confirm?7u:15u))return;
  // Reserve the complete preview response before any paid native operation.
  unsigned char* response=nullptr;
  if(!confirm){response=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(24));if(!response)return;}
  UINT16 attributes[5]{};
  const INT32 first=confirm?-1:static_cast<INT32>(PrivilegeRead(p+7,4)),second=confirm?-1:static_cast<INT32>(PrivilegeRead(p+11,4));
  const int result=role->GetItemBag()->WsExcellentRefine(p[6],first,second,confirm,attributes);
  if(result!=errSuccess){
   if(response)m_poPacketAllocator->Free(reinterpret_cast<PACKET_BUFFER*>(response));
   // Map the native item-domain result at this specific WS boundary.
   if(confirm&&result==errItemCannotUse){
    role->Say(role->GetObjID(),cltTvShow,reinterpret_cast<const char*>(u8"本次洗炼预览已失效，请重新洗炼。"));return;
   }
   int ws=1582;
   switch(result){
    case errItemNotEnough: ws=1579;break;
    case errItemNotEnoughMoneytype02: ws=1598;break;
    case errItemNotIdentified: ws=1621;break;
    case errItemInvalidPos: ws=1570;break;
    case errItemNotFound: ws=1578;break;
    case errItemUnsatisfied: ws=1573;break;
    case errItemTypeMismatch: ws=1571;break;
    case errItemRoleDead: ws=1614;break;
    case errItemStall: ws=1594;break;
    case errItemTrading: ws=1595;break;
    case errNpcNoSuchFunction: ws=3334;break;
   }
   DoErrorCodeNotify(role,ws,0,0);return;
  }
  // Deliver the panel result after inventory, costs and save notifications.
  DoSaveRole(role,FALSE);
  if(response){
   std::memset(response,0,24);response[0]=255;response[1]=1;response[2]=24;response[4]=148;response[5]=3; // Private916 -> proven current400.
   // Offset6..13 is an unconsumed reserved8B area, deliberately all zero.
   for(unsigned i=0;i<5;++i){response[14+2*i]=static_cast<unsigned char>(attributes[i]);response[15+2*i]=static_cast<unsigned char>(attributes[i]>>8);}
   if(!m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(response),24)){
    WRN("excellent preview failed role=%u slot=%u",role->GetObjID(),p[6]);
    role->Say(role->GetObjID(),cltTvShow,reinterpret_cast<const char*>(u8"洗炼结果发送失败，请暂停操作并联系管理员。"));
   }else{
    // The preceding item change concerned the consumed material. Refresh the
    // actual bag slot only after the new preview has been delivered.
    if(auto* saved=role->GetItemBag()->GetItem(CONSLOT_DEFAULT,p[6])){
     DoSendItemChange(role,saved);
     INF("excellent refresh role=%u slot=%u",role->GetObjID(),p[6]);
    }
   }
  }
  return;
 }
 if(command>=72&&command<=77){
  const unsigned expected=(command==72||command==76)?12u:(command==74||command==75)?9u:8u;if(size!=expected)return;
  const unsigned target=(command==72||command==76)?264u:(command==74||command==75)?267u:265u;
  const unsigned length=target==264?20u:target==267?12u:7u;
  auto* response=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(length));if(!response)return;
  UINT16 values[3]{};const int argument=(command==72||command==76)?static_cast<INT32>(PrivilegeRead(p+8,4)):(command==74||command==75)?p[8]:0;
  const int result=role->GetItemBag()->WsRuneService(command,p[6],p[7],argument,values);
  if(result!=errSuccess){m_poPacketAllocator->Free(reinterpret_cast<PACKET_BUFFER*>(response));DoErrorCodeNotify(role,result,0,0);return;}
  std::memset(response,0,length);response[0]=255;response[1]=1;response[2]=static_cast<unsigned char>(length);response[4]=static_cast<unsigned char>(target);response[5]=static_cast<unsigned char>(target>>8);
  if(target==265)response[6]=1;else for(unsigned i=0;i<3;++i){response[6+2*i]=static_cast<unsigned char>(values[i]);response[7+2*i]=static_cast<unsigned char>(values[i]>>8);}
  m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(response),length);
  DoSaveRole(role,FALSE);return;
 }
 if(command==95||command==96||command==71){
  if(size!=(command==95?8u:command==96?16u:10u))return;
  auto* response=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(6));if(!response)return;
  const int result=command==71?role->GetItemBag()->WsRuneInherit(p[6],p[7],p[8],p[9]):role->GetItemBag()->WsWeaponCraft(command,p[6],p[7],command==96?static_cast<INT32>(PrivilegeRead(p+8,4)):0,command==96?static_cast<INT32>(PrivilegeRead(p+12,4)):0);
     if(command==71&&result==WsRuneTransferQuote::QuoteOnly){m_poPacketAllocator->Free(reinterpret_cast<PACKET_BUFFER*>(response));return;}
if(result!=errSuccess){m_poPacketAllocator->Free(reinterpret_cast<PACKET_BUFFER*>(response));DoErrorCodeNotify(role,result,0,0);return;}
  response[0]=255;response[1]=1;response[2]=6;response[3]=0;response[4]=command==71?10:13;response[5]=1;
  m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(response),6);DoSaveRole(role,FALSE);return;
 }
 if(command==242){
  if(size!=8)return;
  // Allocate the success/failure notification before consuming the oil.
  auto* response=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(7));if(!response)return;
  bool failed=true;const int result=role->GetItemBag()->UseDurabilityOil(p[6],p[7],failed);
  if(result!=errSuccess){m_poPacketAllocator->Free(reinterpret_cast<PACKET_BUFFER*>(response));DoErrorCodeNotify(role,result,0,0);return;}
  response[0]=255;response[1]=1;response[2]=7;response[3]=0;response[4]=88;response[5]=1;response[6]=failed?1:0;
  m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(response),7);
  return;
 }
 if(command==93||command==94){
  if(size!=(command==93?12u:6u))return;
  const auto oil=command==93?PrivilegeRead(p+8,4):0;
  if(oil!=0&&oil!=80010&&oil!=80011){DoErrorCodeNotify(role,errItemCannotUse,0,0);return;}
  const int result=role->GetItemBag()->PortableRepair(command==93?p[6]:0,command==93?p[7]:0,static_cast<INT32>(oil),command==94);
  if(result!=errSuccess)DoErrorCodeNotify(role,result,0,0);
  return;
 }
 if(command==79||command==80||command==83){
  if(size!=(command==79?18u:6u))return;
  auto* bag=role->GetItemBag();
  const int result=command==79?bag->WeaponLevelUpPutInSelected(p+6,p+12):command==80?bag->WeaponLevelUpTakeOut():bag->WeaponLevelUpTakeOutImmediately();
  if(result==errSuccess)DoSaveRole(role,FALSE);else DoErrorCodeNotify(role,result,0,0);
  return;
 }
 if(command==265||command==269||command==267||command==900||command==901||command==902||command==903){
  const unsigned expected=command==265?29:command==269?10:command==900?30:command==901?390:command==902?24:command==903?70:286;if(size!=expected)return;
  unsigned char request[386]{};request[0]=static_cast<unsigned char>(command);request[1]=static_cast<unsigned char>(command>>8);std::memcpy(request+2,p+6,size-6);
  int result=role->GetWsPrivilege().ConfigureBattle(role,request,size-4);
  if(result!=errSuccess)DoErrorCodeNotify(role,result,0,0);return;
 }
 if(size!=8)return;
 if(command==216){
  int result=role->GetWsPrivilege().Claim(role,p[6],p[7]);
  if(result!=errSuccess)DoErrorCodeNotify(role,result,0,0);
  else DoSaveRole(role,FALSE);
  return;
 }
 if(command!=613)return;
 const unsigned char type=p[6];
 const unsigned char count=p[7];
 const auto result=role->GetWsPrivilege().Buy(role,type,count);
 if(result==cqyh::privilege::BuyResult::InsufficientFunds){
  const auto* text=reinterpret_cast<const char*>(u8"元宝不足，玛法至尊未购买，本次未扣款。");
  DoChatMessage(role->GetSessionID(),"",0,role->GetObjID(),cltTvShow,text,static_cast<INT32>(std::strlen(text)+1));
  DoErrorCodeNotify(role,errRealMoneyBuyNotEnoughMoney,0,0);
  return;
 }
 if(result!=cqyh::privilege::BuyResult::Ok){
  const auto* text=result==cqyh::privilege::BuyResult::UnsupportedType?
   reinterpret_cast<const char*>(u8"当前仅支持单次购买或续期玛法至尊，本次未扣款。"):
   reinterpret_cast<const char*>(u8"玛法至尊购买条件或配置异常，本次未扣款，请稍后重试。");
  DoChatMessage(role->GetSessionID(),"",0,role->GetObjID(),cltTvShow,text,static_cast<INT32>(std::strlen(text)+1));
  DoErrorCodeNotify(role,errItemInvalidPos,0,0);
  return;
 }
 DoSaveRole(role,FALSE);
}
