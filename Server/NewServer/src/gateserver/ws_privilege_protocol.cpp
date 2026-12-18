#include "ws_privilege_protocol.h"
#include "ws_ui_protocol.h"
#include <algorithm>
#include <cstring>
namespace cqyh::ws { namespace {
// Keep numeric IDs local so protocol unit tests can compile without message enums/PCH.
constexpr unsigned NativeTitleEquip=106;   // ExternalMessage::c2g_title_equip
constexpr unsigned NativeTitleUnequip=107; // ExternalMessage::c2g_title_unequip
constexpr unsigned NativeSyncEquipTitle=83; // ExternalMessage::g2c_sync_equip_title / WS83
unsigned Read(std::span<const std::uint8_t> p,unsigned at,unsigned count){
 unsigned n=0;for(unsigned i=0;i<count;++i)n|=unsigned(p[at+i])<<(8*i);return n;
}
void Put(std::vector<std::uint8_t>& p,unsigned at,unsigned value,unsigned count){
 for(unsigned i=0;i<count;++i)p[at+i]=std::uint8_t(value>>(8*i));
}
}
Result DecodePrivilegeInbound(std::span<const std::uint8_t> p){
 if(p.size()<2)return {Status::Malformed,{}};
 const auto id=Read(p,0,2);
 if(id==265||id==269||id==267||id==900||id==901||id==902||id==903){
  if(p.size()!=(id==265?25u:id==269?6u:id==900?26u:id==901?386u:id==902?20u:id==903?66u:282u))return {Status::Malformed,{}};
  if(id==265&&(p[2]>1||(p[2]&&(p[3]==0||p[3]>100))))return {Status::Malformed,{}};
  if(id==269&&Read(p,2,4)>1)return {Status::Malformed,{}};
  std::vector<std::uint8_t> b(p.size()+4,0);Put(b,0,NativePrivilegeMessage,2);Put(b,2,unsigned(b.size()),2);Put(b,4,id,2);
  std::copy(p.begin()+2,p.end(),b.begin()+6);return {Status::Ok,std::move(b)};
 }
 // WS 613: buy/renew 玛法特权 {type, count}
 if(id==613||id==216){
  if(p.size()!=4)return {Status::Malformed,{}};
  std::vector<std::uint8_t> b(8,0);
  Put(b,0,NativePrivilegeMessage,2);Put(b,2,8,2);Put(b,4,id,2);b[6]=p[2];b[7]=p[3];
  return {Status::Ok,std::move(b)};
 }
 // WS 145/146: equip / unequip title -> native handlers already registered.
 if(id==145){
  if(p.size()!=3)return {Status::Malformed,{}};
  std::vector<std::uint8_t> b(p.begin(),p.end());
  Put(b,0,NativeTitleEquip,2);
  return {Status::Ok,std::move(b)};
 }
 if(id==146){
  if(p.size()!=2)return {Status::Malformed,{}};
  std::vector<std::uint8_t> b(p.begin(),p.end());
  Put(b,0,NativeTitleUnequip,2);
  return {Status::Ok,std::move(b)};
 }
 return {Status::Unsupported,{}};
}
Result EncodePrivilegeOutbound(std::span<const std::uint8_t> p){
 if(p.size()<2)return {Status::Malformed,{}};
 const auto id=Read(p,0,2);
 // Native/WS share id 83 and a 7-byte {roleId,u32 title,u8} layout.
 // Without this codec, Gate suppresses unsupported outbound and hide/wear
 // only shows up as attribute side-effects.
 if(id==NativeSyncEquipTitle){
  if(p.size()!=7)return {Status::Malformed,{}};
  std::vector<std::uint8_t> b(p.begin(),p.end());
  Put(b,0,83,2);
  return {Status::Ok,std::move(b)};
 }
 if(id!=NativePrivilegeMessage)return {Status::Unsupported,{}};
 if(p.size()<6||Read(p,2,2)!=p.size())return {Status::Malformed,{}};
 const auto target=Read(p,4,2);
 if(target==900){
  if(p.size()!=1030)return {Status::Malformed,{}};
  std::vector<std::uint8_t> b(p.begin()+4,p.end());
  // Reuse the established key/action-bar repair for the legacy prefix. A new
  // full snapshot must not overwrite that safe initialization with raw zeros.
  std::vector<std::uint8_t> legacy(b.begin(),b.begin()+514);Put(legacy,0,182,2);
  auto prefix=EncodeUiOutbound(legacy);
  if(prefix.status!=Status::Ok||prefix.bytes.size()!=514)return {Status::Malformed,{}};
  std::copy(prefix.bytes.begin()+2,prefix.bytes.end(),b.begin()+2);
  return {Status::Ok,std::move(b)};
 }
 if(target==916){
  if(p.size()!=24)return {Status::Malformed,{}};
  // Eight reserved bytes precede the five WORD attributes in real current400.
  for(unsigned i=6;i<14;++i)if(p[i])return {Status::Malformed,{}};
  std::vector<std::uint8_t>b(20,0);Put(b,0,916,2);std::copy(p.begin()+6,p.end(),b.begin()+2);return {Status::Ok,std::move(b)};
 }
 if(target==264||target==265||target==267){
  const unsigned length=target==264?20u:target==267?12u:7u;if(p.size()!=length)return {Status::Malformed,{}};
  std::vector<std::uint8_t>b(length-4,0);Put(b,0,target,2);std::copy(p.begin()+6,p.end(),b.begin()+2);return {Status::Ok,std::move(b)};
 }
 if(target==266||target==269){if(p.size()!=6)return {Status::Malformed,{}};std::vector<std::uint8_t>b(2);Put(b,0,target,2);return {Status::Ok,std::move(b)};}
 if(target==297){if(p.size()!=10)return {Status::Malformed,{}};std::vector<std::uint8_t>b(6);Put(b,0,297,2);std::copy(p.begin()+6,p.end(),b.begin()+2);return {Status::Ok,std::move(b)};}
 if(target==344){if(p.size()!=7||p[6]>1)return {Status::Malformed,{}};return {Status::Ok,{88,1,p[6]}};}
 if(target==370){if(p.size()!=10)return {Status::Malformed,{}};std::vector<std::uint8_t> b(6,0);Put(b,0,370,2);std::copy(p.begin()+6,p.end(),b.begin()+2);return {Status::Ok,std::move(b)};}
 if(target!=322)return {Status::Malformed,{}};
 const auto body=p.subspan(6);
 std::vector<std::uint8_t> b(4+body.size(),0);
 Put(b,0,322,2);Put(b,2,unsigned(b.size()),2);
 if(!body.empty())std::copy(body.begin(),body.end(),b.begin()+4);
 return {Status::Ok,std::move(b)};
}
}
