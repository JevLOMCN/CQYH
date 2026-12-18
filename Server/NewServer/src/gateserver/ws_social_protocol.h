#pragma once
#include "ws_protocol.h"
#include "ws_inventory_protocol.h"
#include "ws_chat_metadata.h"
#include "ws_equipment_slots.h"
#include "c2m_message.h"
#include "c2g_message.h"
#include "m2c_message.h"
#include "g2c_message.h"
#include <algorithm>
#include <cstring>

namespace cqyh::ws::social_codec {
using Bytes=std::vector<std::uint8_t>;
inline unsigned Read(std::span<const std::uint8_t> p,std::size_t at,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(p[at+i])<<(8*i);return v;}
inline void Put(Bytes& p,std::size_t at,unsigned v,unsigned n){for(unsigned i=0;i<n;++i)p[at+i]=std::uint8_t(v>>(8*i));}
inline Result Bad(){return {Status::Malformed,{}};}
inline Result No(){return {Status::Unsupported,{}};}
inline Result Good(Bytes p){return {Status::Ok,std::move(p)};}
inline Result Remap(std::span<const std::uint8_t> p,unsigned id){Bytes b(p.begin(),p.end());Put(b,0,id,2);return Good(std::move(b));}
inline bool Name(std::span<const std::uint8_t> from,char* to,std::size_t capacity,bool empty=false){
 auto end=std::find(from.begin(),from.end(),0);auto n=std::size_t(end-from.begin());
 if(end==from.end()||n>=capacity||(!empty&&!n))return false;
 std::memcpy(to,from.data(),n);return true;
}
inline bool MailInbound(unsigned id){return id>=548&&id<=551;}
inline bool MailOutbound(unsigned id){using namespace ExternalMessage;return id==m2c_mail_list_recv||id==m2c_mail_read||id==m2c_mail_delete_success||id==m2c_mail_new_count||id==m2c_mail_get_attach_success;}
inline Result Decode(std::span<const std::uint8_t> p){
 if(p.size()<2)return Bad();using namespace ExternalMessage;const unsigned id=Read(p,0,2);
 if(id==161){
  // WS flex4 + fixed UTF-8 name25 + announcement, optionally NUL-terminated.
  if(p.size()<30||p.size()>130||Read(p,2,2)!=p.size())return Bad();
  C2G_GUILD_CREATE q{};q.wMsg=c2g_guild_create;
  if(!Name(p.subspan(4,25),q.szGuildName,sizeof(q.szGuildName)))return Bad();
  const auto announcement=p.subspan(29);auto end=std::find(announcement.begin(),announcement.end(),0);
  if(end!=announcement.end()&&std::any_of(end,announcement.end(),[](auto c){return c!=0;}))return Bad();const auto n=std::size_t(end-announcement.begin());
  if(n>=GUILD_ANNOUNCE_LEN)return Bad();q.wSize=static_cast<UINT16>(sizeof(q)+n+1);
  Bytes b(q.wSize,0);std::memcpy(b.data(),&q,sizeof(q));std::copy_n(announcement.begin(),n,b.begin()+sizeof(q));return Good(std::move(b));
 }
 if(id==522){
  if(p.size()!=38)return Bad();C2M_FRIEND_ADD q{};q.wMsg=c2m_friend_add;q.dwRoleID=Read(p,2,4);
  if(!Name(p.subspan(6,32),q.szRoleName,sizeof(q.szRoleName),q.dwRoleID!=0))return Bad();
  Bytes b(sizeof(q));std::memcpy(b.data(),&q,sizeof(q));return Good(std::move(b));
 }
 if(id==523||id==524){
  if(p.size()!=(id==523?6u:7u)||!Read(p,2,4))return Bad();
  return Remap(p,id==523?c2m_friend_del:c2m_friend_change_group);
 }
 if(id==525){if(p.size()!=40)return Bad();return Remap(p,c2m_change_info);}
 if(id==526){
  if(p.size()<10||p.size()>2048||Read(p,2,2)!=p.size()||!Read(p,4,4)||p.back()!=0)return Bad();
  return Remap(p,c2m_friend_chat);
 }
 if(id==527||id==528||id==181||id==156){
  if(p.size()!=6||!Read(p,2,4))return Bad();
  const unsigned native=id==527?c2m_personal_enemy_add:id==528?c2m_personal_enemy_del:id==181?c2g_unshield:c2g_compare_achievement;
  return Remap(p,native);
 }
 if(id==588){
  if(p.size()!=38)return Bad();C2M_SHIELD q{};q.wMsg=c2m_shield;q.dwRoleID=Read(p,2,4);
  if(!Name(p.subspan(6,32),q.szRoleName,sizeof(q.szRoleName),q.dwRoleID!=0))return Bad();
  Bytes b(sizeof(q));std::memcpy(b.data(),&q,sizeof(q));return Good(std::move(b));
 }
 if(id==547){
  // WS flex header4, receiver32, subject61, content length4, UTF-8 body.
  if(p.size()<103||p.size()>844||Read(p,2,2)!=p.size())return Bad();
  const auto body=p.subspan(101);auto end=std::find(body.begin(),body.end(),0);auto size=std::size_t(end-body.begin());
  if(end==body.end()||!size||(Read(p,97,4)!=size&&Read(p,97,4)!=size+1))return Bad();
  C2M_MAIL_WRITE q{};q.wMsg=c2m_mail_write;q.wSize=static_cast<UINT16>(sizeof(q)+size+1);q.dwMailContentLen=static_cast<UINT32>(size+1);
  if(!Name(p.subspan(4,32),q.szRoleName,sizeof(q.szRoleName))||!Name(p.subspan(36,61),q.szMailSubject,sizeof(q.szMailSubject)))return Bad();
  Bytes b(q.wSize,0);std::memcpy(b.data(),&q,sizeof(q));std::copy_n(body.begin(),size,b.begin()+sizeof(q));return Good(std::move(b));
 }
 if(id==147||id==148){if(p.size()!=6||!Read(p,2,4))return Bad();return Remap(p,id==147?c2g_trade_ask:c2g_trade_accept);}
 if(id==149){if(p.size()!=6||Read(p,2,4)>0x7fffffff)return Bad();return Remap(p,c2g_trade_set_money);}
 if(id==150){
  if(p.size()!=6||p[2]>=MAX_TRADE_SLOT||p[3]>1)return Bad();
  Bytes b(p.begin(),p.end());Put(b,0,c2g_trade_set_item,2);
  if(p[3]){if(p[4]>=CONSLOT_COUNT)return Bad();EquipmentSlotToNative(b[4],b[5]);}
  return Good(std::move(b));
 }
 if(id>=151&&id<=154){
  if(p.size()!=2)return Bad();const unsigned ids[]={c2g_trade_lock,c2g_trade_confirm,c2g_trade_unlock,c2g_trade_cancel};return Remap(p,ids[id-151]);
 }
 return No();
}
inline void Friend(Bytes& b,std::size_t at,const ExternalMessage::FRIEND_INFO& v){
 Put(b,at,v.dwRoleID,4);std::memcpy(b.data()+at+4,v.szRoleName,sizeof(v.szRoleName));
 std::memcpy(b.data()+at+36,v.szSignature,sizeof(v.szSignature));
 b[at+73]=v.byClass;b[at+74]=v.bySex;b[at+75]=v.byFriendState;
 // Reference leaves these trailing bytes reserved. Native list/change
 // producers do not initialize all legacy scene/intimacy members: never
 // copy allocator residue into the WS client. Real intimacy uses its own
 // dedicated native notification, not these uninitialized legacy bytes.
}
inline Result Encode(std::span<const std::uint8_t> p,const InventorySettings& cfg){
 if(p.size()<2)return Bad();using namespace ExternalMessage;const unsigned id=Read(p,0,2);
 if(id==m2c_create_guild_ack){
  if(p.size()!=sizeof(M2C_CREATE_GUILD_ACK))return Bad();
  Bytes b(27,0);Put(b,0,584,2);auto name=p.subspan(2);auto end=std::find(name.begin(),name.end(),0);
  if(end==name.end())return Bad();std::copy(name.begin(),end,b.begin()+2);return Good(std::move(b));
 }
 if(id==g2c_sync_guild_name){
  if(p.size()!=sizeof(G2C_SYNC_GUILD_NAME))return Bad();return Remap(p,223);
 }
 if(id==m2c_guild_info_ntf){
  if(p.size()<sizeof(M2C_GUILD_INFO_NTF)||Read(p,2,2)!=p.size())return Bad();
  M2C_GUILD_INFO_NTF v{};std::memcpy(&v,p.data(),sizeof(v));
  if(p.size()!=sizeof(v)+std::size_t(v.byMemberCount)*sizeof(GUILD_MEMBER_INFO)
      ||v.byAllianceCount>GUILD_MAX_ALLIANCE_NUM||v.byEnemyCount>64||v.stEventInfo.byEventCount>50)return Bad();
  static_assert(sizeof(GUILD_EVENT_INFO)==21&&sizeof(GUILD_DIPLOMAT_INFO)==36);
  // Actual WS588 stores sparse fixed sections; a native struct memcpy would
  // shift every member behind the much larger native history/building blocks.
  Bytes b(4+7960+std::size_t(v.byMemberCount)*52,0);Put(b,0,588,2);Put(b,2,unsigned(b.size()),2);
  auto put=[&](std::size_t off,unsigned value,unsigned n){Put(b,4+off,value,n);};
  auto copy=[&](std::size_t off,const void* src,std::size_t n){std::memcpy(b.data()+4+off,src,n);};
  auto text=[&](std::size_t off,const char* src,std::size_t capacity){copy(off,src,std::size_t(std::find(src,src+capacity,0)-src));};
  put(0,v.dwGuildID,4);text(4,v.szGuildName,sizeof(v.szGuildName));put(29,v.byLevel,1);put(30,v.byMemberCount,1);
  put(31,v.dwGuildMoney,4);put(35,v.dwCreateTime,4);put(39,v.dwLeaderID,4);
  text(43,v.szLeaderName,sizeof(v.szLeaderName));text(75,v.szCreaterName,sizeof(v.szCreaterName));text(107,v.szNotice,sizeof(v.szNotice));
  put(308,v.dwAttackCD,4);put(312,v.dwProtectionTime,4);copy(316,v.wStorageRight,14);
  const unsigned history=(std::min)(unsigned(v.stEventInfo.byEventCount),10u);put(330,history,1);copy(331,v.stEventInfo.stEventInfo,history*21);
  auto diplomacy=[&](std::size_t offset,const GUILD_DIPLOMAT_INFO& entry){
   put(offset,entry.byType,1);put(offset+1,entry.dwGuildID,4);put(offset+5,entry.dwLastTime,4);
   put(offset+9,entry.byLevel,1);put(offset+10,entry.byMemberCount,1);text(offset+11,entry.szGuildName,sizeof(entry.szGuildName));
  };
  const unsigned allies=(std::min)(unsigned(v.byAllianceCount),10u);put(1592,allies,1);
  for(unsigned i=0;i<allies;++i)diplomacy(1593+i*36,v.stAlliance[i]);
  put(1953,v.byEnemyCount,1);for(unsigned i=0;i<v.byEnemyCount;++i)diplomacy(1954+i*36,v.stEnemy[i]);
  put(4258,v.nHerb,4);put(4262,v.nWood,4);put(4266,v.nCrystal,4);put(4270,v.nSilver,4);put(4274,v.nProsperity,4);
  for(unsigned i=0;i<v.byMemberCount;++i){
   GUILD_MEMBER_INFO member{};std::memcpy(&member,p.data()+sizeof(v)+i*sizeof(member),sizeof(member));const auto off=7960+std::size_t(i)*52;
   put(off,member.dwRoleID,4);text(off+4,member.szRoleName,sizeof(member.szRoleName));put(off+36,member.byPosition,1);
   put(off+37,member.byLevel,1);put(off+38,member.byClass,1);put(off+39,unsigned(member.nSceneID),4);put(off+43,unsigned(member.nLastLoginTime),4);
   put(off+51,(member.byFlag&GUILD_FLAG_IS_CHAT_FORBIDDEN)!=0,1);
  }
  return Good(std::move(b));
 }
 if(id==m2c_personal_enemy_add||id==m2c_personal_enemy_del){
  if(p.size()!=6||!Read(p,2,4))return Bad();return Remap(p,id==m2c_personal_enemy_add?538:539);
 }
 if(id==g2c_shield_ack){
  if(p.size()!=sizeof(G2C_SHIELD_ACK))return Bad();G2C_SHIELD_ACK q{};std::memcpy(&q,p.data(),sizeof(q));
  Bytes b(38,0);Put(b,0,250,2);Put(b,2,q.dwRoleID,4);std::memcpy(b.data()+6,q.szRoleName,sizeof(q.szRoleName));return Good(std::move(b));
 }
 if(id==g2c_unshield_ack){if(p.size()!=sizeof(G2C_UNSHIELD_ACK))return Bad();return Remap(p,251);}
 if(id==g2c_sync_shield_list){
  if(p.size()<5||Read(p,2,2)!=p.size()||p.size()!=5+std::size_t(p[4])*4)return Bad();return Remap(p,68);
 }
 if(id==g2c_compare_achievement){
  // Pinned Shipping handler D53CC0 reads role@4 and the native saved blob@12.
  if(p.size()<14||p.size()>65535||Read(p,2,2)!=p.size()||!Read(p,4,4)||Read(p,8,4)>0x7fffffff)return Bad();
  return Remap(p,219);
 }
 if(id==m2c_self_info){if(p.size()!=sizeof(M2C_SELF_INFO))return Bad();return Remap(p,530);}
 if(id==m2c_friend_list){
  if(p.size()<6||Read(p,2,2)!=p.size()||p.size()!=6+std::size_t(p[5])*sizeof(FRIEND_INFO_WITH_GROUP))return Bad();
  Bytes b(6+std::size_t(p[5])*82,0);Put(b,0,531,2);Put(b,2,static_cast<unsigned>(b.size()),2);b[4]=p[4];b[5]=p[5];
  for(unsigned i=0;i<p[5];++i){FRIEND_INFO_WITH_GROUP v{};std::memcpy(&v,p.data()+6+i*sizeof(v),sizeof(v));Friend(b,6+i*82,v.stFriendInfo);b[6+i*82+80]=v.byGroup;b[6+i*82+81]=v.bMutual;}
  return Good(std::move(b));
 }
 if(id==m2c_friend_info_change){
  if(p.size()!=sizeof(M2C_FRIEND_INFO_CHANGE))return Bad();M2C_FRIEND_INFO_CHANGE v{};std::memcpy(&v,p.data(),sizeof(v));Bytes b(82,0);Put(b,0,532,2);Friend(b,2,v.stFriendInfo);return Good(std::move(b));
 }
 if(id==m2c_friend_add){
  if(p.size()!=sizeof(M2C_FRIEND_ADD))return Bad();M2C_FRIEND_ADD v{};std::memcpy(&v,p.data(),sizeof(v));Bytes b(39,0);Put(b,0,533,2);Put(b,2,v.dwRoleID,4);std::memcpy(b.data()+6,v.szRoleName,sizeof(v.szRoleName));b[38]=v.bMutual;return Good(std::move(b));
 }
 if(id==m2c_friend_del){if(p.size()!=sizeof(M2C_FRIEND_DEL))return Bad();return Remap(p,534);}
 if(id==m2c_friend_added_by||id==m2c_friend_deleted_by){
  if(p.size()!=sizeof(M2C_FRIEND_ADDED_BY))return Bad();Bytes b(38,0);Put(b,0,id==m2c_friend_added_by?535:536,2);std::copy(p.begin()+2,p.end(),b.begin()+2);return Good(std::move(b));
 }
 if(id==m2c_friend_chat){
  if(p.size()<11||Read(p,2,2)!=p.size())return Bad();
  const auto level=cqyh::ws_chat::FriendLevel(p.data(),p.size());
  const auto textEnd=level?p.size()-cqyh::ws_chat::FriendTagSize:p.size();
  if(textEnd<11||p[textEnd-1]!=0||std::find(p.begin()+9,p.begin()+textEnd-1,0)!=p.begin()+textEnd-1)return Bad();
  // Keep the original legacy prefix and text plus authenticated MS metadata.
  // The new-client bridge consumes this suffix; it is never rendered as text.
  return Remap(p,537);
 }
 if(id==m2c_mail_write_success){if(p.size()!=sizeof(M2C_MAIL_WRITE_SUCCESS))return Bad();return Remap(p,574);}
 if(id==g2c_trade_state_change){if(p.size()!=sizeof(G2C_TRADE_STATE_CHANGE))return Bad();return Remap(p,215);}
 if(id==g2c_trade_set_money){if(p.size()!=sizeof(G2C_TRADE_SET_MONEY))return Bad();return Remap(p,217);}
 if(id==g2c_trade_set_item){
  if(p.size()<sizeof(G2C_TRADE_SET_ITEM)||Read(p,2,2)!=p.size()||p[8]>=MAX_TRADE_SLOT||p[9]>1)return Bad();
  Bytes b(p.begin(),p.begin()+10);Put(b,0,216,2);
  if(p[9]){if(!cfg.encodeItemRecord)return Bad();std::size_t used=0;auto item=cfg.encodeItemRecord(p.subspan(10),used);if(item.status!=Status::Ok||used!=p.size()-10)return Bad();b.insert(b.end(),item.bytes.begin(),item.bytes.end());}
  else if(p.size()!=10)return Bad();
  Put(b,2,static_cast<unsigned>(b.size()),2);return Good(std::move(b));
 }
 return No();
}
}
