#include "ws_quest_catalog.h"
#include <Windows.h>
#include "std_type.h"
#include "t2c_message.h"
#include "c2t_message.h"
#include "g2c_message.h"
#include "c2g_message.h"
#include "c2m_message.h"
#include "m2c_message.h"
#include "ws_rank_policy.h"
#include "ws_commerce_message.h"
#include "ws_protocol.h"
#include "ws_mount_protocol.h"
#include "ws_inventory_protocol.h"
#include "error_def.h"
#include "zlib.h"
#include <array>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
using namespace cqyh::ws;
namespace {
unsigned checked=0;
void Check(bool ok,const char* why){++checked;if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
std::uint64_t Get(const std::vector<std::uint8_t>& b,unsigned o,unsigned n){std::uint64_t v=0;for(unsigned i=0;i<n;++i)v|=static_cast<std::uint64_t>(b[o+i])<<(8*i);return v;}
template<class T> auto Bytes(const T& t){return std::span(reinterpret_cast<const std::uint8_t*>(&t),sizeof(T));}
}
int main(){
 { // Actual main-route framing must admit private bodies before helper projection.
  Check(ClientPacketSize(904)==10&&ClientPacketSize(906)==0&&ClientPacketSize(908)==0,"owned feature request carriers registered in real Gate framing");
  Check(908<ExternalMessage::max_message_count&&!ClientPacketSize(1024),"consignment carrier passes actual Asio maximum, invalid previous carrier is not registered");
  _putenv_s("CQYH_WS_COMMERCE_ENABLED","1");
  { // All five current mall operations must survive the REAL main transport table.
   const unsigned opcodes[]={598,599,600,602,603};
   const unsigned sizes[]={2,6,42,2,2};
   const unsigned natives[]={ExternalMessage::c2m_check_real_money,ExternalMessage::c2m_check_real_money_shop_data,ExternalMessage::c2m_real_money_buy,ExternalMessage::c2m_real_money_shop_log,ExternalMessage::c2m_sale_info};
   for(unsigned i=0;i<5;i++){
    auto registered=ClientPacketSize(opcodes[i]);
    int asioSize=registered?(*registered?*registered:-1):0;
    Check(opcodes[i]<ExternalMessage::max_message_count&&asioSize==sizes[i],"all mall operations have positive real Asio framing");
    std::vector<std::uint8_t> request(sizes[i],0);request[0]=opcodes[i]&255;request[1]=opcodes[i]>>8;
    if(opcodes[i]==600){request[2]=1;request[6]=1;}
    auto translated=DecodeInbound(request);
    Check(translated.status==Status::Ok&&Get(translated.bytes,0,2)==natives[i],"all five mall operations reach real native handlers");
    auto shortRequest=request;shortRequest.pop_back();Check(DecodeInbound(shortRequest).status==Status::Malformed,"mall truncated request rejected");
    request.push_back(0);Check(DecodeInbound(request).status==Status::Malformed,"mall trailing request rejected");
   }
   Check(!ClientPacketSize(601),"unregistered adjacent opcode remains rejected; no broad bypass");
  }
  for(unsigned op:{614,615,617,618,619,620,621}){
   unsigned len=op==614||op==615?6:op==617?9:op==618?10:op==619?14:2;
   std::vector<std::uint8_t> carrier(len+4,0);carrier[0]=908&255;carrier[1]=908>>8;carrier[2]=carrier.size();carrier[4]=op&255;carrier[5]=op>>8;
   const auto size=ClientPacketSize(908);int transportSize=size?(*size?*size:-1):0;
   // Same lower-layer predicate and variable-length table entry used by Asio.
   Check((carrier[0]|(unsigned(carrier[1])<<8))<ExternalMessage::max_message_count&&transportSize==-1&&Get(carrier,2,2)==carrier.size(),"all consignment operations admitted before business decoding");
   auto command=DecodeInbound(carrier);
   Check(command.status==Status::Ok&&Get(command.bytes,0,2)==ExternalMessage::ws_commerce_message&&Get(command.bytes,4,2)==op+1000,"consignment operation reaches real native business after transport framing");
  }
  _putenv_s("CQYH_WS_COMMERCE_ENABLED","");
  std::vector<std::uint8_t> rank{0x88,3,10,0,0,0,0,0,0,0};
  Check(DecodeInbound(rank).status==Status::Ok,"current ranking request reaches real main decoder");
  rank[2]=89;Check(DecodeInbound(rank).status==Status::Malformed,"rank enum sentinel rejected in main decoder");
  std::vector<std::uint8_t> identity(74,0);auto put=[&](std::vector<std::uint8_t>& b,unsigned at,unsigned v,unsigned n){for(unsigned i=0;i<n;i++)b[at+i]=static_cast<std::uint8_t>(v>>(8*i));};
  put(identity,0,ExternalMessage::ws_commerce_message,2);put(identity,2,identity.size(),2);put(identity,4,905,2);put(identity,6,42,4);identity[10]='R';identity[43]=1;
  auto r=EncodeOutbound(identity,"test");Check(r.status==Status::Ok&&r.bytes.size()==70&&Get(r.bytes,0,2)==905&&ValidServerFrame(r.bytes),"real rank identity survives commerce fallback and global frame validator");
  std::vector<std::uint8_t> appearance(36,0);put(appearance,0,511,2);put(appearance,2,appearance.size(),2);put(appearance,4,907,2);put(appearance,6,392,2);put(appearance,8,1,4);for(unsigned at=20;at<32;at+=4)put(appearance,at,0xffffffffu,4);
  auto a=EncodeOutbound(appearance,"test");Check(a.status==Status::Ok&&a.bytes.size()==34&&Get(a.bytes,0,2)==907&&ValidServerFrame(a.bytes),"real appearance carrier survives privilege route and global frame validator");
  a.bytes.pop_back();Check(!ValidServerFrame(a.bytes),"private variable frame keeps declared size guard");
 }
 { // Real frame synchronization is what unlocks the new client's movement.
  ExternalMessage::G2C_SYNC_FRAME frame{};frame.wMsg=ExternalMessage::g2c_sync_frame;frame.nFrame=0x55667788;
  auto wire=EncodeOutbound(Bytes(frame),"test");
  Check(wire.status==Status::Ok&&wire.bytes.size()==6&&Get(wire.bytes,0,2)==38&&Get(wire.bytes,2,4)==0x55667788&&ValidServerFrame(wire.bytes),"real native frame count is preserved in the legacy WS profile for version adapter");
  Check(EncodeOutbound(Bytes(frame).first(5),"test").status==Status::Malformed,"truncated frame synchronization rejected");
 }
 { // A saved high-byte title must survive login sync; WS durations are minutes.
  std::vector<std::uint8_t> titles{24,0,16,0,147,2,147,0,0,0,0,2,255,255,255,255};
  unsigned seconds=7*86400;std::memcpy(titles.data()+7,&seconds,4);
  auto out=EncodeOutbound(titles,"test");Check(out.status==Status::Ok&&out.bytes[4]==147&&out.bytes[5]==2&&Get(out.bytes,7,4)==10080&&Get(out.bytes,12,4)==0xffffffffu&&ValidServerFrame(out.bytes),"saved titles include147, exact week minutes and permanent sentinel");
  titles[11]=147;Check(EncodeOutbound(titles,"test").status==Status::Malformed,"duplicate saved title rejected");titles[11]=2;titles[5]=3;Check(EncodeOutbound(titles,"test").status==Status::Malformed,"title count mismatch rejected");titles[5]=2;titles.pop_back();Check(EncodeOutbound(titles,"test").status==Status::Malformed,"truncated saved title rejected");
  for(unsigned duration:{0u,59u,60u,604800u,0xffffffffu}){
   ExternalMessage::G2C_ADD_TITLE title{};title.wMsg=ExternalMessage::g2c_add_title;title.nTitleID=147;title.nExpireTime=static_cast<INT32>(duration);
   auto wire=EncodeOutbound(Bytes(title),"test");Check(wire.status==Status::Ok&&Get(wire.bytes,0,2)==213&&wire.bytes[2]==147&&Get(wire.bytes,3,4)==(duration==0xffffffffu?duration:duration/60),"title addition uses same WS minutes contract as persisted title list");
  }
 }

 for(int type=0;type<rlTotal;++type){
  std::vector<std::uint8_t> req(10,0);req[0]=92;req[1]=2;std::memcpy(req.data()+2,&type,4);int page=2;std::memcpy(req.data()+6,&page,4);
  auto out=DecodeInbound(req);Check(out.status==Status::Ok&&Get(out.bytes,0,2)==ExternalMessage::c2m_query_ranklist&&Get(out.bytes,2,4)==unsigned(cqyh::ranking::WsMarker|(type<<8)|cqyh::ranking::Native(type)),"all rank categories dispatch to native persistence-backed lists");
  ExternalMessage::M2C_QUERY_RANKLIST data{};data.wMsg=ExternalMessage::m2c_query_ranklist;data.byRankListType=128|type;data.wSelfRank=301;data.wLastSelfRank=400;data.nTotalPage=11;data.llKey[0]=42;data.llValue[0]=37;data.wLastRank[0]=450;
  auto wire=EncodeOutbound(Bytes(data),"test");Check(wire.status==Status::Ok&&wire.bytes.size()==191&&Get(wire.bytes,0,2)==662&&wire.bytes[2]==type&&Get(wire.bytes,7,4)==11&&Get(wire.bytes,171,2)==450&&ValidServerFrame(wire.bytes),"ranking returns exact count and full sixteen-bit historical positions");
  Check(Get(wire.bytes,91,8)==(cqyh::ranking::IsLevel(type)?(37ull<<56):37ull),"level ranking uses the actual WS high-byte level representation");
 }
 {std::vector<std::uint8_t> req(10,0);req[0]=92;req[1]=2;req[6]=255;req[7]=255;req[8]=255;req[9]=255;Check(DecodeInbound(req).status==Status::Malformed,"negative ranking page rejected");req.resize(9);Check(DecodeInbound(req).status==Status::Malformed,"truncated ranking request rejected");}
 for(int cls=0;cls<7;++cls){ExternalMessage::M2C_SYNC_ROLE_INFO data{};data.wMsg=ExternalMessage::m2c_sync_role_info;data.dwRoleID=42;data.byClass=cls;data.bySex=2;std::memcpy(data.szRoleName,"OfflineRole",12);std::memcpy(data.szGuildName,"Guild",6);auto out=EncodeOutbound(Bytes(data),"test");Check(out.status==Status::Ok&&out.bytes.size()==66&&out.bytes[38]==cls&&out.bytes[39]==2&&out.bytes[6]=='O'&&out.bytes[41]=='G'&&ValidServerFrame(out.bytes),"offline ranking identities preserve names and seven-class metadata");}

 for(unsigned command:{516,521}){std::vector<std::uint8_t> request(command==516?6:7,0);request[0]=std::uint8_t(command);request[1]=std::uint8_t(command>>8);request[2]=42;if(command==521)request[6]=1;
 auto native=DecodeInbound(request);Check(native.status==Status::Ok&&native.bytes.size()==sizeof(ExternalMessage::C2M_TEAM_INVITE)&&Get(native.bytes,0,2)==ExternalMessage::c2m_team_invite&&Get(native.bytes,2,4)==42&&native.bytes[6]==1,"WS team request actually reaches native invite with a valid distribution");request[2]=0;Check(DecodeInbound(request).status==Status::Malformed,"zero team target rejected");}
 for(unsigned answer:{0,1}){std::array<std::uint8_t,8> response{238,0,42,0,0,0,0,std::uint8_t(answer)};auto decoded=DecodeInbound(response);Check(decoded.status==Status::Ok&&Get(decoded.bytes,0,2)==ExternalMessage::c2m_team_answer&&decoded.bytes[7]==answer,"team accept/reject keeps original response semantics");}
 ExternalMessage::M2C_TEAM_ANSWER invite{};invite.wMsg=ExternalMessage::m2c_team_answer;invite.dwAnswerRequestRoleID=42;invite.byAnswerType=0;std::memcpy(invite.szRequestRoleName,"Inviter",8);auto inviteWire=EncodeOutbound(Bytes(invite),"test");Check(inviteWire.status==Status::Ok&&inviteWire.bytes.size()==40&&Get(inviteWire.bytes,2,4)==42&&inviteWire.bytes[7]==0&&std::memcmp(inviteWire.bytes.data()+8,"Inviter",8)==0&&ValidServerFrame(inviteWire.bytes),"actual native25-byte invitation becomes WS32-byte name at the correct offset");
 for(int cls=0;cls<7;++cls){
  std::vector<std::uint8_t> roster(sizeof(ExternalMessage::M2C_TEAM_JOIN)+2*sizeof(ExternalMessage::TEAM_MEMBER_BASEINFO),0);
  auto* header=reinterpret_cast<ExternalMessage::M2C_TEAM_JOIN*>(roster.data());header->wMsg=ExternalMessage::m2c_team_join;header->wSize=std::uint16_t(roster.size());header->dwTeamID=123;header->dwLeadID=42;header->nMemberSizeLimit=11;header->byAssignType=1;header->byMemberCount=2;
  for(int i=0;i<2;++i){auto& member=header->stTeamMemberList[i];member.dwRoleID=42+i;std::memcpy(member.szRoleName,i?"Member":"Inviter",8);member.bySex=1;member.byClass=std::uint8_t(cls);member.byState=std::uint8_t(i);}
  auto joined=EncodeOutbound(roster,"test");Check(joined.status==Status::Ok&&joined.bytes.size()==55+2*39&&Get(joined.bytes,2,2)==joined.bytes.size()&&Get(joined.bytes,49,2)==2&&joined.bytes[55+37]==cls&&joined.bytes[55+39+38]==3&&ValidServerFrame(joined.bytes),"all seven native member classes and offline state survive WS roster expansion");
  roster.pop_back();Check(EncodeOutbound(roster,"test").status==Status::Malformed,"truncated team roster rejected");
 }
 {std::array<std::uint8_t,4> request{57,0,2,8};auto expanded=DecodeInbound(request);Check(expanded.status==Status::Ok&&expanded.bytes.size()==4&&Get(expanded.bytes,0,2)==ExternalMessage::c2g_buy_container_slot&&expanded.bytes[2]==2&&expanded.bytes[3]==8,"WS warehouse expansion reaches original gold purchase handler");request[3]=0;Check(DecodeInbound(request).status==Status::Malformed,"zero expansion count rejected before debit");ExternalMessage::G2C_CONTAINER_SIZE_CHANGE notify{};notify.wMsg=ExternalMessage::g2c_container_size_change;notify.byConSlot=2;notify.byConSize=24;auto wire=EncodeOutbound(Bytes(notify),"test");Check(wire.status==Status::Ok&&wire.bytes==std::vector<std::uint8_t>({137,0,2,24})&&ValidServerFrame(wire.bytes),"warehouse gold purchase has its actual WS137 completion");}
 {std::array<std::uint8_t,22> query{};query.fill(255);query[0]=20;query[1]=0;auto request=DecodeInbound(query);Check(request.status==Status::Ok&&Get(request.bytes,2,4)==0xffffffffu&&std::all_of(request.bytes.begin()+6,request.bytes.end(),[](auto v){return v==0;}),"WS cached CRCs never suppress the native full inspect reply");}

 for(unsigned command:{79,80,83}){
  std::vector<std::uint8_t> request(command==79?14:2,255);request[0]=static_cast<std::uint8_t>(command);request[1]=0;
  auto result=DecodeInbound(request);
  Check(result.status==Status::Ok&&result.bytes.size()==request.size()+4&&Get(result.bytes,0,2)==511&&Get(result.bytes,4,2)==command,"weapon upgrade request reaches selected native handler");
  Check(std::equal(request.begin()+2,request.end(),result.bytes.begin()+6),"all selected weapon material positions preserved");
  request.push_back(0);Check(DecodeInbound(request).status==Status::Malformed,"weapon request rejects trailing bytes");
 }
 ExternalMessage::G2C_WEAPON_LEVEL_UP_PUT_IN submitted{};submitted.wMsg=ExternalMessage::g2c_weapon_level_up_put_in;
 auto submitWire=EncodeOutbound(Bytes(submitted),"test");Check(submitWire.status==Status::Ok&&submitWire.bytes==std::vector<std::uint8_t>({0,1}),"submit reaches WS256 through full Gate");
 ExternalMessage::G2C_WEAPON_LEVEL_UP_TAKE_OUT retrieved{};retrieved.wMsg=ExternalMessage::g2c_weapon_level_up_take_out;
 auto retrieveWire=EncodeOutbound(Bytes(retrieved),"test");Check(retrieveWire.status==Status::Ok&&retrieveWire.bytes==std::vector<std::uint8_t>({1,1}),"retrieve reaches WS257 through full Gate");
 for(unsigned value:{0,1}){ExternalMessage::G2C_WEAPON_LEVEL_UP_RESULT trial{};trial.wMsg=ExternalMessage::g2c_weapon_level_up_result;trial.byResult=static_cast<UINT8>(value);auto wire=EncodeOutbound(Bytes(trial),"test");Check(wire.status==Status::Ok&&wire.bytes==std::vector<std::uint8_t>({2,1,static_cast<std::uint8_t>(value ? 0 : 1)}),"trial result reaches WS258 through full Gate");}

 const std::array<std::uint8_t,10> talentInject{1,1,0,0,0,0,0,0,0,0};
 auto talentRequest=DecodeInbound(talentInject);
 Check(talentRequest.status==Status::Ok&&talentRequest.bytes.size()==14&&Get(talentRequest.bytes,0,2)==510&&Get(talentRequest.bytes,2,2)==14&&Get(talentRequest.bytes,4,2)==257,"normal talent request traverses full Gate routing to native510");
 auto seventhTalent=talentInject;seventhTalent[2]=6;Check(DecodeInbound(seventhTalent).status==Status::Ok,"seventh talent slot reaches native");
 auto invalidTalent=talentInject;invalidTalent[2]=7;Check(DecodeInbound(invalidTalent).status==Status::Malformed,"full routing rejects invalid talent slot before mutation");
 const std::array<std::uint8_t,6> talentPowerQuery{21,0,42,0,0,0};
 auto powerRequest=DecodeInbound(talentPowerQuery);Check(powerRequest.status==Status::Ok&&std::equal(powerRequest.bytes.begin(),powerRequest.bytes.end(),talentPowerQuery.begin(),talentPowerQuery.end()),"role power query retains verified native/WS layout");
 ExternalMessage::G2C_SYNC_ROLE_POW talentPower{};talentPower.wMsg=ExternalMessage::g2c_sync_role_pow;talentPower.dwRoleID=42;talentPower.nPow=123;
 auto talentPowerWire=EncodeOutbound(Bytes(talentPower),"test");Check(talentPowerWire.status==Status::Ok&&talentPowerWire.bytes.size()==10&&Get(talentPowerWire.bytes,0,2)==86&&Get(talentPowerWire.bytes,6,4)==123&&ValidServerFrame(talentPowerWire.bytes),"talent power actually reaches valid WS86 through full Gate routing");
 ExternalMessage::G2C_EQUIP_RUNE equippedRune{};equippedRune.wMsg=ExternalMessage::g2c_equip_rune;equippedRune.wSpellID=1534;equippedRune.byRuneSlot=5;equippedRune.bySpellLevel=3;
 auto equippedRuneWs=EncodeOutbound(Bytes(equippedRune),"test");
 Check(equippedRuneWs.status==Status::Ok&&equippedRuneWs.bytes.size()==6&&Get(equippedRuneWs.bytes,0,2)==101&&Get(equippedRuneWs.bytes,2,2)==1534&&equippedRuneWs.bytes[4]==5&&equippedRuneWs.bytes[5]==3,"native rune equip reaches actual WS101 preserving skill/rune/rank");
 for(unsigned n=2;n<sizeof(equippedRune);++n)Check(EncodeOutbound(Bytes(equippedRune).first(n),"test").status==Status::Malformed,"truncated rune equip rejected");
 RuneRefinementState refinement;refinement.Request(1,5);refinement.ready=true;refinement.runes={32011,32151};
 LoginAckSettings runeSettings{};runeSettings.refinement=&refinement;
 ExternalMessage::G2C_RUNE_ITEM runeAck{};runeAck.wMsg=ExternalMessage::g2c_rune_item;runeAck.byResult=errSuccess;
 auto runeFeedback=EncodeOutbound(Bytes(runeAck),"",runeSettings);
 Check(runeFeedback.status==Status::Ok&&runeFeedback.bytes.size()==6&&Get(runeFeedback.bytes,0,2)==255&&Get(runeFeedback.bytes,2,2)==32011&&Get(runeFeedback.bytes,4,2)==32151,"native rune success reaches WS255 through full outbound routing");
 auto organized=DecodeInbound(std::array<std::uint8_t,3>{58,0,1});
 Check(organized.status==Status::Ok&&organized.bytes==std::vector<std::uint8_t>({57,0,1}),"WS58 routes to native organize bag");
 const std::array<std::uint8_t,4> ready642{0x82,0x02,0xff,0xff};
 auto ready=DecodeInbound(ready642);
 Check(ready.status==Status::Ok&&Get(ready.bytes,0,2)==12&&Get(ready.bytes,2,4)==1,"current Shipping642 enters native scene, opaque body is not an error code");
 for(unsigned n=0;n<4;++n)Check(DecodeInbound(std::span(ready642).first(n)).status!=Status::Ok,"truncated642 rejected");
 const std::array<std::uint8_t,5> longReady{0x82,0x02,0,0,0};
 Check(DecodeInbound(longReady).status==Status::Malformed,"oversized642 rejected");
 static_assert(sizeof(ExternalMessage::LOGIN_ROLE_DATA)==86);
 static_assert(sizeof(ExternalMessage::C2T_CREATE_ROLE)==33);
 std::array<std::uint8_t,40> create{};create[0]=0xea;create[1]=3;
 const char* chinese="\xe8\xa7\x92\xe8\x89\xb2";std::memcpy(create.data()+2,chinese,6);
 create[34]=2;create[35]=6;create[36]=3;create[37]=4;create[38]=5;create[39]=0xff;
 auto decoded=DecodeCreateRole(create);Check(decoded.status==Status::Ok&&decoded.bytes.size()==33,"create shape");
 Check(Get(decoded.bytes,27,1)==2&&Get(decoded.bytes,28,1)==6&&Get(decoded.bytes,32,1)==0,"class/sex/reserved skin mapping");
 Check(std::memcmp(decoded.bytes.data()+2,chinese,6)==0,"UTF8 name preservation");
 for(unsigned n=0;n<40;++n)Check(DecodeCreateRole(std::span(create).first(n)).status==Status::Malformed,"truncated create");
 auto bad=create;bad[35]=7;Check(DecodeCreateRole(bad).status==Status::Malformed,"class7 rejected");
 bad=create;bad[34]=3;Check(DecodeCreateRole(bad).status==Status::Malformed,"sex3 rejected");
 bad=create;bad[34]=0;Check(DecodeCreateRole(bad).bytes[27]==1,"legacy male0 explicit");
 bad=create;std::fill(bad.begin()+2,bad.begin()+34,'A');Check(DecodeCreateRole(bad).status==Status::Malformed,"unterminated name rejected");
 bad=create;std::fill(bad.begin()+2,bad.begin()+27,'A');bad[27]=0;Check(DecodeCreateRole(bad).status==Status::Malformed,"native name overflow rejected");
 bad=create;bad[2]=0xe8;bad[3]=0;Check(DecodeCreateRole(bad).status==Status::Malformed,"split UTF8 rejected");
 Check(!ClientPacketSize(65535)&&ClientPacketSize(1001)==164&&ClientPacketSize(12)==10,"input allowlist");
 std::array<std::uint8_t,4092> inflated{};uLongf count=inflated.size();auto table=ReferenceMessageSizeTable();
 Check(table.size()>8&&table.size()<4092&&uncompress(inflated.data(),&count,table.data(),static_cast<uLong>(table.size()))==Z_OK&&count==4092,"reference table inflate");
 Check(inflated[360*4]==94&&inflated[360*4+1]==0,"negotiated seventh talent snapshot length94");
 Check(inflated[900*4]==2&&inflated[900*4+1]==4,"owned full settings snapshot size1026");
 Check(ClientPacketSize(900)==26&&ClientPacketSize(901)==386,"new F12 request lengths isolated from legacy layouts");
 Check(ClientPacketSize(902)==20,"two current damage protection rows length20");
 Check(ClientPacketSize(903)==66,"four current basic protection rows length66");
 std::vector<std::uint8_t> basicRequest(66,0);basicRequest[0]=135;basicRequest[1]=3;auto basicDecoded=DecodeInbound(basicRequest);Check(basicDecoded.status==Status::Ok&&basicDecoded.bytes.size()==70,"basic protection reaches native envelope");basicRequest.pop_back();Check(DecodeInbound(basicRequest).status==Status::Malformed,"truncated basic protection rejected");
 std::vector<std::uint8_t> protectionRequest(20,0);protectionRequest[0]=134;protectionRequest[1]=3;Check(DecodeInbound(protectionRequest).status==Status::Ok,"damage protection reaches native handler");
 std::vector<std::uint8_t> currentBattle(26,0);currentBattle[0]=132;currentBattle[1]=3;
 Check(DecodeInbound(currentBattle).status==Status::Ok,"current battle reaches native privilege envelope");
 currentBattle.pop_back();Check(DecodeInbound(currentBattle).status==Status::Malformed,"current battle short rejected");
 std::vector<std::uint8_t> currentFilter(386,0);currentFilter[0]=133;currentFilter[1]=3;
 Check(DecodeInbound(currentFilter).status==Status::Ok,"1536 group filter reaches native envelope");
 std::vector<std::uint8_t> settingsFull(1030,0);settingsFull[0]=255;settingsFull[1]=1;settingsFull[2]=6;settingsFull[3]=4;settingsFull[4]=132;settingsFull[5]=3;
 settingsFull[6+255*4]=0x78;settingsFull[6+121*4]=0xff;
 auto settingsResult=EncodeOutbound(settingsFull,"test");
 Check(settingsResult.status==Status::Ok&&settingsResult.bytes.size()==1026&&settingsResult.bytes[2+255*4]==0x78&&settingsResult.bytes[2+121*4]==0,"all settings survive private outbound except authoritative membership");

 Check(crc32(0,inflated.data(),static_cast<uInt>(count))==0x3858dbbe,"current legacy WS profile CRC including deployed protocol extensions");
 ExternalMessage::LOGIN_ROLE_DATA role{};role.dwRoleID=0x12345678;std::memcpy(role.szRoleName,chinese,6);
 std::strcpy(role.szGuildName,"Guild");role.byClass=6;role.bySex=2;role.byHairType=3;role.byHairColor=4;role.byFaceType=5;role.byLevel=40;
 role.nSceneTempID=142;role.nAvatar[0]=321;role.nAvatar[1]=654;role.nAvatar[2]=987;role.dwSaveTime=12345;
 auto ack=EncodeCreateRoleAck(role);Check(ack.status==Status::Ok&&ack.bytes.size()==96&&Get(ack.bytes,0,2)==1005,"create ack shape");
 Check(Get(ack.bytes,2,4)==0x12345678&&Get(ack.bytes,63,1)==6&&Get(ack.bytes,64,1)==2&&Get(ack.bytes,70,4)==142,"role offsets");
 Check(Get(ack.bytes,75,4)==321&&Get(ack.bytes,87,4)==12345&&ack.bytes[95]==0,"role avatar/time/reserved");
 auto list=EncodeRoleList(std::span(&role,1));Check(list.status==Status::Ok&&list.bytes.size()==849&&list.bytes[2]==1&&Get(list.bytes,3,4)==0x12345678,"list stride");
 std::array<ExternalMessage::LOGIN_ROLE_DATA,10> many{};Check(EncodeRoleList(many).status==Status::Malformed,"list capacity bound");
 Check(EncodeRoleList({}).bytes.size()==849,"empty list fixed shape");
 auto invalid=role;invalid.byClass=8;Check(EncodeCreateRoleAck(invalid).status==Status::Malformed,"foreign internal class rejected");
 ExternalMessage::T2C_LOGIN_ACK login{};login.wMsg=1002;login.wSize=sizeof(login);
 LoginAckSettings cfg;cfg.openingDate="2026-11-27";cfg.openingNode=1;
 auto la=EncodeLoginAck("test",Bytes(login),cfg);Check(la.status==Status::Ok&&la.bytes.size()==90+table.size()&&Get(la.bytes,2,2)==la.bytes.size(),"login shape includes the current compressed profile");
 Check(Get(la.bytes,71,4)==0x4a6e,"weekly and military login capabilities disabled; other default bits retained");
 for(auto flags:{0u,0x400u,0x1000u,0x1400u,0xffffffffu}) {
     auto custom=cfg;custom.clientOptions=flags;
     auto reply=EncodeLoginAck("test",Bytes(login),custom);
     Check(reply.status==Status::Ok&&Get(reply.bytes,71,4)==(flags&~0x1400u),"custom profiles cannot re-enable promotions");
     auto expected=la.bytes;auto actual=reply.bytes;
     for(unsigned i=71;i<75;++i){expected[i]=0;actual[i]=0;}
     Check(actual==expected,"promotion policy changes only the four login option bytes");
 }
 Check(la.bytes[69]==1&&la.bytes[70]==129&&Get(la.bytes,75,4)==1&&std::memcmp(la.bytes.data()+79,"2026-11-27",10)==0,"login explicit settings");
 Check(std::all_of(la.bytes.begin()+37,la.bytes.begin()+69,[](auto x){return x==0;}),"password not leaked");
 Check(EncodeOutbound(Bytes(login),"test").status==Status::Malformed,"date never guessed");
 cfg.openingDate="invalid";Check(EncodeLoginAck("test",Bytes(login),cfg).status==Status::Malformed,"invalid deployment date");
 auto selected=EncodeSelectRoleAck(0x12345678);Check(selected.bytes.size()==6&&Get(selected.bytes,0,2)==1003&&Get(selected.bytes,2,4)==0x12345678,"select is1003 not1005");
 Check(EncodeSelectRoleAck(0).status==Status::Malformed,"zero role id rejected");
 ExternalMessage::G2C_SYNC_GAME_DATA_BEGIN data{};data.wMsg=12;data.dwRoleID=123;data.dwSceneTempID=142;data.byClass=6;data.bySex=2;data.byLevel=40;
 data.dwExp=0xfedcba98;data.dwMaxExp=0xffffffff;data.wPosX=1234;data.wPosY=2345;data.wPosZ=123;data.wMaxLevel=100;
 auto gd=EncodeGameDataBegin(data);Check(gd.status==Status::Ok&&gd.bytes.size()==176,"game data mapped");
 Check(Get(gd.bytes,10,8)==0xfedcba98&&Get(gd.bytes,18,8)==0xffffffff&&Get(gd.bytes,114,2)==1234&&gd.bytes[130]==6,"exp widening and class coords");
 ExternalMessage::G2C_ENTER_SCENE scene{};scene.wMsg=39;scene.nSceneTempID=142;scene.nSceneID=12345;scene.byWeather=99;scene.wX=1234;scene.wY=2345;scene.wZ=123;
 auto sc=EncodeEnterScene(scene,SceneSettings{static_cast<std::uint32_t>(scene.nSceneID),0});Check(sc.bytes.size()==17&&Get(sc.bytes,6,4)==12345&&sc.bytes[10]==0,"route uses real native instance, weather is not a line-load state");
 Check(EncodeOutbound(Bytes(scene),"test").status==Status::Unsupported,"scene requires context");
 ExternalMessage::G2C_LEAVE_SCENE leave{};leave.wMsg=40;
 auto left=EncodeOutbound(Bytes(leave),"test");Check(left.status==Status::Ok&&left.bytes==std::vector<std::uint8_t>({40,0}),"leave scene releases old client scene");
 ExternalMessage::G2C_CHANGESCENE_ENTER transfer{};transfer.wMsg=41;transfer.nSceneTempID=57;transfer.nSceneID=16777217;transfer.wDestX=123;transfer.wDestY=456;transfer.wDestZ=789;
 cfg.sceneRouteId=16777217;cfg.sceneState=0;
 transfer.dwGameServerID=0xdeadbeef;transfer.byIsInJump=1;
 auto moved=EncodeOutbound(Bytes(transfer),"test",cfg);Check(moved.status==Status::Ok&&moved.bytes.size()==23&&Get(moved.bytes,0,2)==41&&Get(moved.bytes,2,4)==0&&Get(moved.bytes,6,4)==57&&Get(moved.bytes,10,4)==16777217&&Get(moved.bytes,14,2)==123&&Get(moved.bytes,18,2)==789&&moved.bytes[22]==1&&ValidServerFrame(moved.bytes),"transfer41 starts real client loading and clears uninitialized GS bytes");
 std::array<std::uint8_t,2> unknown{255,3};Check(EncodeOutbound(unknown,"test").status==Status::Unsupported,"unknown outbound never passthrough");
 Check(EncodeOutbound({},"test").status==Status::Malformed,"short header");
 ExternalMessage::G2C_SYNC_GAME_DATA_END finished{};finished.wMsg=33;finished.dwRoleID=123;
 auto done=EncodeOutbound(Bytes(finished),"test");Check(done.status==Status::Ok&&done.bytes.size()==6&&Get(done.bytes,2,4)==123,"sync-end must release loading");
 ExternalMessage::T2C_ERROR_NOTIFY error{};error.wMsg=1001;error.nErrCode=272;error.nParam1=-1;
 auto er=EncodeOutbound(Bytes(error),"test");Check(er.status==Status::Ok&&Get(er.bytes,2,4)==272&&Get(er.bytes,6,4)==0xffffffff,"error fields preserved");
 ExternalMessage::T2C_PING_ACK ping{};ping.wMsg=1010;ping.dwPingTick=12345;
 LoginAckSettings pingSettings;pingSettings.openingNode=7;
 auto gatewayPing=EncodeOutbound(Bytes(ping),"test",pingSettings);
 Check(gatewayPing.status==Status::Ok&&gatewayPing.bytes.size()==14&&Get(gatewayPing.bytes,2,4)==12345&&Get(gatewayPing.bytes,6,4)==(32367u&~0x1400u)&&Get(gatewayPing.bytes,10,4)==7,"gateway heartbeat preserves echo/node and keeps weekly/military disabled after login");
 Check(ValidServerFrame(gatewayPing.bytes)&&!ValidServerFrame(Bytes(ping)),"native6B ping cannot pass WS advertised14B framing");
 for(std::size_t n=2;n<sizeof(ping);++n)Check(EncodeOutbound(Bytes(ping).first(n),"test",pingSettings).status==Status::Malformed,"truncated gateway ping rejected");
 auto longPing=std::vector<std::uint8_t>(Bytes(ping).begin(),Bytes(ping).end());longPing.push_back(0);
 Check(EncodeOutbound(longPing,"test",pingSettings).status==Status::Malformed,"gateway ping native trailing bytes rejected");
 ExternalMessage::G2C_SYNC_ROLE_POS corrected{};corrected.wMsg=ExternalMessage::g2c_sync_role_pos;
 corrected.dwRoleID=123;corrected.wCurrentX=456;corrected.wCurrentY=789;corrected.wCurrentZ=64;corrected.wFaceDirection=7168;corrected.byMoveState=1;
 auto correction=EncodeOutbound(Bytes(corrected),"test");
 Check(correction.status==Status::Ok&&correction.bytes.size()==15&&Get(correction.bytes,0,2)==44&&Get(correction.bytes,2,4)==123&&Get(correction.bytes,6,2)==456&&Get(correction.bytes,8,2)==789&&Get(correction.bytes,10,2)==64&&Get(correction.bytes,12,2)==7168&&correction.bytes[14]==1&&ValidServerFrame(correction.bytes),"position correction preserves native coordinates/heading instead of being suppressed");
 for(std::size_t n=2;n<sizeof(corrected);++n)Check(EncodeOutbound(Bytes(corrected).first(n),"test").status==Status::Malformed,"truncated position correction rejected");
 auto oversizedCorrection=std::vector<std::uint8_t>(Bytes(corrected).begin(),Bytes(corrected).end());oversizedCorrection.push_back(0);
 Check(EncodeOutbound(oversizedCorrection,"test").status==Status::Malformed,"oversized position correction rejected");
 corrected.dwRoleID=0;Check(EncodeOutbound(Bytes(corrected),"test").status==Status::Malformed,"zero position-correction actor rejected");
 ExternalMessage::G2C_CHAR_PASSIVE_MOVE passive{};passive.wMsg=ExternalMessage::g2c_char_passive_move;
 passive.dwCharID=123;passive.byMoveState=3;passive.wDestX=456;passive.wDestY=789;passive.wDestZ=64;passive.wFaceDirection=128;passive.wDuration=6;
 auto pushed=EncodeOutbound(Bytes(passive),"test");
 Check(pushed.status==Status::Ok&&pushed.bytes.size()==17&&Get(pushed.bytes,0,2)==49&&Get(pushed.bytes,2,4)==123&&pushed.bytes[6]==3&&Get(pushed.bytes,7,2)==456&&Get(pushed.bytes,9,2)==789&&Get(pushed.bytes,11,2)==64&&Get(pushed.bytes,13,2)==128&&Get(pushed.bytes,15,2)==6&&ValidServerFrame(pushed.bytes),"forced movement keeps actor/type/XYZ/heading/frame duration in actual WS17B frame");
 for(std::size_t n=2;n<sizeof(passive);++n)Check(EncodeOutbound(Bytes(passive).first(n),"test").status==Status::Malformed,"truncated forced movement rejected");
 std::vector<std::uint8_t> attributes(4+sizeof(ExternalMessage::ATTR_DATA));attributes[0]=14;attributes[2]=static_cast<std::uint8_t>(attributes.size());
 ExternalMessage::ATTR_DATA attr{};attr.byAttrID=16;attr.nAttrValue=54321;std::memcpy(attributes.data()+4,&attr,sizeof(attr));
 auto at=EncodeOutbound(attributes,"test");Check(at.status==Status::Ok&&at.packets[0].size()==1413&&Get(at.packets[0],7+16*7,4)==54321&&at.packets[0][6+200*7]==200,"attribute full record mapping");
 attributes.push_back(0);Check(EncodeOutbound(attributes,"test").status==Status::Malformed,"attribute trailing record rejected");
 std::vector<std::uint8_t> book(4+sizeof(ExternalMessage::SPELL_DATA));book[0]=18;book[2]=static_cast<std::uint8_t>(book.size());
 ExternalMessage::SPELL_DATA spell{};spell.wID=3200;spell.byRuneSlot=2;spell.bySpellLevel=3;spell.wCurPts=456;std::memcpy(book.data()+4,&spell,sizeof(spell));
 auto bk=EncodeOutbound(book,"test");Check(bk.status==Status::Ok&&bk.bytes.size()==18&&Get(bk.bytes,8,4)==1&&Get(bk.bytes,12,2)==3200&&Get(bk.bytes,14,2)==456&&bk.bytes[16]==2&&bk.bytes[17]==3,"spell actual records reordered");
 ExternalMessage::G2C_SYNC_SPELL_SLOT slots{};slots.wMsg=19;
 for(unsigned i=0;i<sizeof(slots.astSlot)/sizeof(slots.astSlot[0]);++i)slots.astSlot[i].bySlotID=static_cast<std::uint8_t>(i);
 slots.astSlot[0].wSpellID=3200;auto sk=EncodeOutbound(Bytes(slots),"test");Check(sk.status==Status::Ok&&sk.bytes.size()==132&&Get(sk.bytes,5,2)==3200&&sk.bytes[128]==31,"shortcut expand32");
 ExternalMessage::G2C_SYNC_ITEM_BAG emptyBag{};emptyBag.wMsg=17;emptyBag.wSize=sizeof(emptyBag);
 Check(EncodeOutbound(Bytes(emptyBag),"test").bytes.size()==10,"proven empty bag encoding");emptyBag.byItemCount=1;
 Check(EncodeOutbound(Bytes(emptyBag),"test").status==Status::Malformed,"nonempty missing records rejected");
 cfg.openingDate="2026-11-27";cfg.sceneRouteId=1;cfg.sceneState=0;
 Check(EncodeOutbound(Bytes(scene),"test",cfg).status==Status::Ok,"configured scene context");
 std::array<std::uint8_t,10> load{};load[0]=12;load[2]=255;auto ld=DecodeInbound(load);
 Check(ld.status==Status::Ok&&ld.bytes.size()==6&&Get(ld.bytes,2,4)==1,"fieldless WS load complete -> success");
 std::array<std::uint8_t,6> run{17,0,2,0,3,0};Check(DecodeInbound(run).bytes==std::vector<std::uint8_t>(run.begin(),run.end()),"run Y X order preserved");
 std::array<std::uint8_t,6> unimplemented{30,0,0,0,0,0};Check(ClientPacketSize(30)==6&&DecodeInbound(unimplemented).status==Status::Unsupported,"known framing is not dispatch authorization");
 ExternalMessage::G2C_CHAR_APPEAR appear{};appear.wMsg=60;appear.byAppearType=1;appear.stAppearData.dwCharID=123;appear.stAppearData.byMoveState=1;
 appear.stAppearData.wCurrentX=2345;appear.stAppearData.wCurrentY=3456;appear.stAppearData.wCurrentZ=123;appear.stAppearData.wFaceDirection=45;appear.stAppearData.byLifePercent=100;appear.stAppearData.byMountID=2;
 auto ap=EncodeOutbound(Bytes(appear),"test");Check(ap.status==Status::Ok&&ap.bytes.size()==20&&Get(ap.bytes,3,4)==123&&Get(ap.bytes,8,2)==2345&&ap.bytes[16]==100,"entity appear exact offsets");
 std::vector<std::uint8_t> batch(4+sizeof(ExternalMessage::CHAR_APPEAR_DATA));batch[0]=61;batch[2]=static_cast<std::uint8_t>(batch.size());std::memcpy(batch.data()+4,&appear.stAppearData,sizeof(appear.stAppearData));
 auto bp=EncodeOutbound(batch,"test");Check(bp.status==Status::Ok&&bp.bytes.empty()&&bp.packets.size()==1&&bp.packets[0]==ap.bytes,"native list emits independently encryptable appears");
 ExternalMessage::G2C_SYNC_ROLE_DATA view{};view.wMsg=64;view.dwRoleID=123;std::memcpy(view.szName,chinese,6);view.byClass=6;view.bySex=2;view.byHairType=3;
 view.nMaxHp=54321;view.nMaxMp=12345;view.anAvatar[0]=321;view.anAvatar[1]=654;view.dwGuildID=987;auto va=EncodeOutbound(Bytes(view),"test");
 Check(va.status==Status::Ok&&va.bytes.size()==133&&va.bytes[7]==6&&Get(va.bytes,20,4)==321&&Get(va.bytes,32,4)==54321&&Get(va.bytes,118,4)==987&&std::memcmp(va.bytes.data()+84,chinese,6)==0,"player64 semantic fields");
 ExternalMessage::G2C_SYNC_NPC_DATA npc{};npc.wMsg=65;npc.dwNpcID=456;npc.nTemplateID=1351;npc.byQuality=3;npc.byLevel=5;npc.nMaxHp=1000;
 auto np=EncodeOutbound(Bytes(npc),"test");Check(np.status==Status::Ok&&Get(np.bytes,6,2)==1351&&Get(np.bytes,8,2)==0&&np.bytes[10]==3,"NPC short template and reserved zeros");
 npc.nTemplateID=70000;Check(EncodeOutbound(Bytes(npc),"test").status==Status::Unsupported,"NPC template cannot truncate");
 ExternalMessage::G2C_SYNC_NPC_EX_DATA pet{};pet.wMsg=66;pet.dwNpcID=0x10000123;pet.nTemplateID=2486;pet.byQuality=3;pet.byLevel=60;pet.nMaxHp=500;pet.byType=2;pet.byPetLevel=1;pet.dwHostID=123;std::memcpy(pet.szHostName,chinese,6);
 auto petReply=EncodeOutbound(Bytes(pet),"test");Check(petReply.status==Status::Ok&&petReply.bytes.size()==58&&Get(petReply.bytes,0,2)==66&&Get(petReply.bytes,2,4)==pet.dwNpcID&&Get(petReply.bytes,6,2)==2486&&Get(petReply.bytes,8,2)==0,"hosted NPC extended58 framing");
 Check(petReply.bytes[10]==3&&petReply.bytes[11]==60&&Get(petReply.bytes,12,4)==500&&petReply.bytes[16]==2&&petReply.bytes[17]==1&&Get(petReply.bytes,18,4)==123&&std::memcmp(petReply.bytes.data()+22,chinese,6)==0&&petReply.bytes.back()==0,"hosted NPC owner and combat fields");
 for(unsigned length=2;length<sizeof(pet);++length)Check(EncodeOutbound(Bytes(pet).first(length),"test").status==Status::Malformed,"truncated hosted NPC rejected");
 pet.nTemplateID=65536;Check(EncodeOutbound(Bytes(pet),"test").status==Status::Unsupported,"hosted NPC template cannot truncate");pet.nTemplateID=2486;
 std::memset(pet.szHostName,'x',sizeof(pet.szHostName));Check(EncodeOutbound(Bytes(pet),"test").status==Status::Malformed,"unterminated hosted NPC owner rejected");
 std::vector<std::uint8_t> nonempty(6+28,0);nonempty[0]=17;nonempty[2]=static_cast<std::uint8_t>(nonempty.size());nonempty[5]=1;
 auto rec=nonempty.data()+6;rec[0]=3;rec[1]=0x78;rec[5]=0x56;rec[9]=100;rec[13]=0;rec[14]=1;rec[15]=123;rec[19]=200;
 cfg.isEquipmentTemplate=[](std::uint32_t id){return id==100;};
 auto bag=EncodeOutbound(nonempty,"test",cfg);Check(bag.status==Status::Ok&&bag.bytes.size()==55&&bag.bytes[10]==15&&Get(bag.bytes,19,4)==100&&bag.bytes[23]==0&&bag.bytes[24]==1,"nonempty new equipment record converted");
 for(unsigned binding=0;binding<=4;++binding){auto deferred=nonempty;deferred[6+23]=static_cast<std::uint8_t>(binding);auto converted=EncodeOutbound(deferred,"test",cfg);Check(converted.status==Status::Ok&&converted.bytes[10+23]==0,"deferred binding remains currently unbound in WS without changing native policy");}
 auto bound=nonempty;bound[6+23]=10;auto boundResult=EncodeOutbound(bound,"test",cfg);Check(boundResult.status==Status::Ok&&boundResult.bytes[10+23]==10,"actually bound item remains bound");
 Check(Get(bag.bytes,11,8)==0x5600000078ull&&Get(bag.bytes,25,4)==123&&Get(bag.bytes,29,4)==200,"opaque GUID and durability retained");
 for(unsigned n=6;n<nonempty.size();++n){auto cut=nonempty;cut.resize(n);cut[2]=static_cast<std::uint8_t>(n);Check(EncodeOutbound(cut,"test",cfg).status==Status::Malformed,"truncated item bounded read");}
 auto normal=nonempty;normal[6+9]=101;normal[6+13]=1;auto nb=EncodeOutbound(normal,"test",cfg);Check(nb.status==Status::Ok&&nb.bytes.size()==48,"ordinary item version15 base38");
 auto unsupported=nonempty;unsupported[6+26]=2;Check(EncodeOutbound(unsupported,"test",cfg).status==Status::Unsupported,"role signature semantics require adapter");
 std::vector<std::uint8_t> equips(sizeof(ExternalMessage::G2C_SYNC_ROLE_EQUIP_DATA)+28,0);equips[0]=35;equips[2]=static_cast<std::uint8_t>(equips.size());equips[4]=123;equips[sizeof(ExternalMessage::G2C_SYNC_ROLE_EQUIP_DATA)-1]=1;
 std::copy(nonempty.begin()+6,nonempty.end(),equips.begin()+sizeof(ExternalMessage::G2C_SYNC_ROLE_EQUIP_DATA));auto eq=EncodeOutbound(equips,"test",cfg);
 Check(eq.status==Status::Ok&&eq.bytes.size()==86&&Get(eq.bytes,4,4)==123&&eq.bytes[40]==1&&eq.bytes[41]==15,"role equipment35 retains item record");
 auto upgrades=nonempty;upgrades[6+24]=3;upgrades[6+25]=0x38;
 for(auto v:{1,42,0,255,5,6,7,8,0,0,1,2,3,0})upgrades.push_back(static_cast<std::uint8_t>(v));upgrades[2]=static_cast<std::uint8_t>(upgrades.size());
 auto up=EncodeOutbound(upgrades,"test",cfg);Check(up.status==Status::Ok&&up.bytes.size()==73&&Get(up.bytes,36,4)==0x83803,"equipment optional flags projected");
 Check(up.bytes[44]==1&&Get(up.bytes,45,2)==42&&up.bytes[53]==255&&up.bytes[54]==5&&up.bytes[56]==6&&up.bytes[57]==7&&up.bytes[58]==8,"identified random luck upgrade survive");
 Check(Get(up.bytes,65,4)==0x00030201,"socket colors preserved");

 const int destinyIds[]={99900030,99900046,99900047,99900061,99900074,99900104,99900204};
 const int destinyAttribute[]={0,1,2,3,4,0,1};
 for(int cls=0;cls<7;++cls)for(int level=1;level<=7;++level){
  auto record=nonempty;record[6+24]=1;record[6+25]=0x10;
  const unsigned id=destinyIds[cls];for(int i=0;i<4;++i)record[6+9+i]=static_cast<std::uint8_t>(id>>(8*i));
  record.push_back(1);record.push_back(static_cast<std::uint8_t>(level));
  record.push_back((cls==0||cls==3||cls==4||cls==5)?static_cast<std::uint8_t>(level):0);
  record.push_back((cls==1||cls==6)?static_cast<std::uint8_t>(level):0);
  record.push_back(cls==2?static_cast<std::uint8_t>(level):0);record.push_back(0);record.push_back(0);
  record[2]=static_cast<std::uint8_t>(record.size());auto converted=EncodeOutbound(record,"test",cfg);
  Check(converted.status==Status::Ok&&Get(converted.bytes,19,4)==id&&Get(converted.bytes,11,8)==0x5600000078ull,"destiny item and GUID survive full Gate");
  Check(converted.bytes[50]==level&&converted.bytes[51]==0,"destiny level is initialized without pending trial/failure");
  for(int a=0;a<5;++a)Check(converted.bytes[52+a]==(a==destinyAttribute[cls]?level:0),"only the correct destiny main attribute reaches client tooltip");
 }

 // A weapon may now carry upgrades of any main attribute, independently of
 // its required class. Verify actual native ItemInfo -> WS tooltip conversion.
 for(int id:destinyIds)for(int kind=0;kind<5;++kind){
  auto record=nonempty;record[6+24]=1;record[6+25]=0x10;
  for(int i=0;i<4;++i)record[6+9+i]=static_cast<std::uint8_t>(unsigned(id)>>(8*i));
  record.push_back(1);record.push_back(1);
  record.push_back(static_cast<std::uint8_t>(0x80|(kind==0?1:0)|(kind==3?8:0)));
  record.push_back(kind==1?1:0);record.push_back(static_cast<std::uint8_t>((kind==2?1:0)|(kind==4?8:0)));
  record.push_back(0);record.push_back(0);record[2]=static_cast<std::uint8_t>(record.size());
  const auto converted=EncodeOutbound(record,"test",cfg);
  Check(converted.status==Status::Ok,"five-attribute native record accepted");
  for(int i=0;i<5;++i)Check(converted.bytes[52+i]==(i==kind?1:0),"cross-class upgrade reaches correct WS attribute");
 }
 for(unsigned id=99999100;id<=99999118;++id){
  auto record=nonempty;for(unsigned a=0;a<4;++a)record[6+9+a]=static_cast<std::uint8_t>(id>>(8*a));record[6+13]=6;record[6+14]=0;
  auto settings=cfg;settings.isEquipmentTemplate=[](std::uint32_t value){return value>=99999100&&value<=99999118;};
  auto wire=EncodeOutbound(record,"test",settings);Check(wire.status==Status::Ok&&wire.bytes[23]==0&&wire.bytes[24]==15&&Get(wire.bytes,19,4)==id,"wargear delta maps recovery storage to actual WS equipment15");
  auto snapshot=equips;std::copy(record.begin()+6,record.end(),snapshot.begin()+sizeof(ExternalMessage::G2C_SYNC_ROLE_EQUIP_DATA));auto detail=EncodeOutbound(snapshot,"test",settings);
  Check(detail.status==Status::Ok&&detail.bytes[54]==0&&detail.bytes[55]==15,"wargear role panel35 snapshot uses same slot as item delta");
 }
 {auto record=nonempty;unsigned id=421;for(unsigned a=0;a<4;++a)record[6+9+a]=static_cast<std::uint8_t>(id>>(8*a));record[6+13]=6;record[6+14]=0;auto wire=EncodeOutbound(record,"test",cfg);Check(wire.status==Status::Ok&&wire.bytes[23]==0&&wire.bytes[24]==15,"legacy421 recovery stone remains a visible item at equipment15");}
 auto hidden=upgrades;hidden[6+28+1+2+1+4]=1;Check(EncodeOutbound(hidden,"test",cfg).status==Status::Unsupported,"hidden upgrade data never silently discarded");
 auto pendingWeapon=hidden;pendingWeapon[6+28]=2;pendingWeapon[6+28+1+2+1+5]=3;
 auto pendingWire=EncodeOutbound(pendingWeapon,"test",cfg);auto expectedPending=up.bytes;expectedPending[44]=2;
 Check(pendingWire.status==Status::Ok&&pendingWire.bytes==expectedPending,"retrieved weapon stays visible with pending trial marker; hidden roll not leaked");

 cfg.openingDate="2026-11-27";auto loginSequence=EncodeOutbound(Bytes(login),"test",cfg);
 Check(loginSequence.status==Status::Ok&&loginSequence.bytes.empty()&&loginSequence.packets.size()==2,"login result is ordered packet batch only");
 Check(loginSequence.packets[0]==la.bytes&&Get(loginSequence.packets[0],0,2)==1002,"login ACK remains first packet");
 Check(loginSequence.packets[1].size()==3&&Get(loginSequence.packets[1],0,2)==1012&&loginSequence.packets[1][2]==0,"service state follows login ACK");
 Check(ClientPacketSize(1013)==2,"read-only launcher status framing");
 auto status=EncodeStatus(1,7);Check(status.status==Status::Ok&&status.bytes.size()==8&&Get(status.bytes,0,2)==1014&&status.bytes[2]==1&&status.bytes[3]==1&&Get(status.bytes,4,4)==7,"ready status wire contract");
 Check(EncodeStatus(3,0).status==Status::Malformed,"invalid status rejected");
 ExternalMessage::G2C_PING_ACK gamePing{};gamePing.wMsg=45;gamePing.dwPingTick=0xfedcba98;
 auto gp=EncodeOutbound(Bytes(gamePing),"test");Check(gp.status==Status::Ok&&gp.bytes.size()==6&&Get(gp.bytes,2,4)==0xfedcba98,"game ping preserves tick bit pattern");
 ExternalMessage::G2C_CHAR_WALK walking{};walking.wMsg=46;walking.dwCharID=0x100000ab;walking.wSpeed=8;walking.wDestX=0x1234;walking.wDestY=0xabcd;
 auto wk=EncodeOutbound(Bytes(walking),"test");Check(wk.status==Status::Ok&&wk.bytes.size()==12&&Get(wk.bytes,2,4)==0x100000ab&&Get(wk.bytes,6,2)==8&&Get(wk.bytes,8,2)==0x1234&&Get(wk.bytes,10,2)==0xabcd,"walk exact fields and attribute units");
 ExternalMessage::G2C_CHAR_RUN running{};running.wMsg=47;running.dwCharID=321;running.wSpeed=5;running.wDestX=0xabcd;running.wDestY=0x1234;
 auto rn=EncodeOutbound(Bytes(running),"test");Check(rn.status==Status::Ok&&rn.bytes.size()==12&&Get(rn.bytes,6,2)==5&&Get(rn.bytes,8,2)==0xabcd&&Get(rn.bytes,10,2)==0x1234,"outbound run remains X then Y");
 ExternalMessage::G2C_CHAR_STOP stopped{};stopped.wMsg=48;stopped.dwCharID=321;stopped.byForce=1;stopped.wCurrentX=123;stopped.wCurrentY=456;stopped.wCurrentZ=789;
 auto st=EncodeOutbound(Bytes(stopped),"test");Check(st.status==Status::Ok&&st.bytes.size()==13&&st.bytes[6]==1&&Get(st.bytes,7,2)==123&&Get(st.bytes,9,2)==456&&Get(st.bytes,11,2)==789,"stop has unaligned coordinates and opaque parameter");
 ExternalMessage::G2C_OBJECT_ROTATE rotating{};rotating.wMsg=50;rotating.dwCharID=321;rotating.wDuration=125;rotating.wFaceDirection=768;
 auto rt=EncodeOutbound(Bytes(rotating),"test");Check(rt.status==Status::Ok&&rt.bytes.size()==10&&Get(rt.bytes,6,2)==125&&Get(rt.bytes,8,2)==768,"rotation milliseconds and direction retain values");
 for(auto p:{Bytes(gamePing),Bytes(walking),Bytes(running),Bytes(stopped),Bytes(rotating)}){
   for(std::size_t n=2;n<p.size();++n)Check(EncodeOutbound(p.first(n),"test").status==Status::Malformed,"truncated movement packet rejected");
 }
 std::array<std::uint8_t,2> portal{15,0};Check(DecodeInbound(portal).status==Status::Unsupported,"WS15 portal cannot become native stop");
 Check(EncodeStatus(1,7).status==Status::Ok&&ClientPacketSize(1013)==2,"status extension retained during movement update");
 ExternalMessage::G2C_SYNC_HP hp{};hp.wMsg=ExternalMessage::g2c_sync_hp;hp.dwCharID=0x100000ab;hp.nCurrentHp=12345;hp.nMaxHp=98765;
 auto hpWire=EncodeOutbound(Bytes(hp),"test");Check(hpWire.status==Status::Ok&&hpWire.bytes.size()==14&&Get(hpWire.bytes,0,2)==78&&Get(hpWire.bytes,2,4)==hp.dwCharID&&Get(hpWire.bytes,6,4)==12345&&Get(hpWire.bytes,10,4)==98765,"HP uses true current and max, never invents full health");
 hp.nCurrentHp=0;auto deadHp=EncodeOutbound(Bytes(hp),"test");Check(Get(deadHp.bytes,6,4)==0&&Get(deadHp.bytes,10,4)==98765,"zero HP retained");
 ExternalMessage::G2C_SYNC_MP mp{};mp.wMsg=ExternalMessage::g2c_sync_mp;mp.nCurrentMp=321;
 auto mpWire=EncodeOutbound(Bytes(mp),"test");Check(mpWire.status==Status::Ok&&mpWire.bytes.size()==6&&Get(mpWire.bytes,0,2)==79&&Get(mpWire.bytes,2,4)==321,"MP current value typed mapping");
 mp.nCurrentMp=0;Check(Get(EncodeOutbound(Bytes(mp),"test").bytes,2,4)==0,"zero MP retained");
 ExternalMessage::G2C_SYNC_SPELL_CHARGES charges{};charges.wMsg=ExternalMessage::g2c_sync_spell_charges;charges.wSpellID=1204;charges.byCharges=2;charges.dwRechargeMS=10000;
 static_assert(sizeof(charges)==9&&ExternalMessage::g2c_sync_spell_charges==295);
 auto chargeWire=EncodeOutbound(Bytes(charges),"test");Check(chargeWire.status==Status::Ok&&chargeWire.bytes.size()==14&&Get(chargeWire.bytes,0,2)==350&&Get(chargeWire.bytes,2,2)==1204&&chargeWire.bytes[6]==2&&Get(chargeWire.bytes,10,4)==10000&&Get(chargeWire.bytes,4,2)==0&&Get(chargeWire.bytes,7,3)==0&&ValidServerFrame(chargeWire.bytes),"reference350 charged skill state and reserved offsets");
 charges.byCharges=0;Check(EncodeOutbound(Bytes(charges),"test").bytes[6]==0,"empty charges retained");
 charges.dwRechargeMS=0x80000000u;Check(EncodeOutbound(Bytes(charges),"test").status==Status::Malformed,"negative reference recharge time rejected");
 charges.dwRechargeMS=0;charges.wSpellID=0;Check(EncodeOutbound(Bytes(charges),"test").status==Status::Malformed,"empty charged skill id rejected");
 charges.wSpellID=1204;for(unsigned n=2;n<sizeof(charges);++n)Check(EncodeOutbound(Bytes(charges).first(n),"test").status==Status::Malformed,"truncated native charge metadata rejected");
 ExternalMessage::G2C_SYNC_ATTR_CHANGE change{};change.wMsg=ExternalMessage::g2c_sync_attr_change;change.byAttrID=16;change.nAttrValue=123456;
 auto changed=EncodeOutbound(Bytes(change),"test");Check(changed.status==Status::Ok&&changed.bytes.size()==7&&Get(changed.bytes,0,2)==77&&changed.bytes[2]==16&&Get(changed.bytes,3,4)==123456,"max HP delta reaches WS77");
 change.byAttrID=18;change.nAttrValue=8;Check(Get(EncodeOutbound(Bytes(change),"test").bytes,3,4)==8,"walk-speed delta retains server units");
 for(auto id:{27,28,32,33,39,40,41,42,43,44,46,47,48,49,53,54,55,56,57,58,59,60,61,62,63,64}){change.byAttrID=static_cast<std::uint8_t>(id);Check(EncodeOutbound(Bytes(change),"test").status==Status::Unsupported,"conflicting native attribute never reinterpreted as WS same id");}
 std::vector<std::uint8_t> safeAttrs(4+3*sizeof(ExternalMessage::ATTR_DATA),0);safeAttrs[0]=14;safeAttrs[2]=static_cast<std::uint8_t>(safeAttrs.size());
 attr.byAttrID=16;attr.nAttrValue=456;std::memcpy(safeAttrs.data()+4,&attr,sizeof(attr));attr.byAttrID=27;attr.nAttrValue=999;std::memcpy(safeAttrs.data()+4+sizeof(attr),&attr,sizeof(attr));attr.byAttrID=56;attr.nAttrValue=42;std::memcpy(safeAttrs.data()+4+2*sizeof(attr),&attr,sizeof(attr));
 auto filtered=EncodeOutbound(safeAttrs,"test");Check(filtered.status==Status::Ok&&Get(filtered.packets[0],7+16*7,4)==456&&Get(filtered.packets[0],7+27*7,4)==0&&Get(filtered.packets[0],7+56*7,4)==0,"full attribute table suppresses penetration/lifesteal and combo/skill-flag collisions");
 ExternalMessage::G2C_SYNC_ROLE_AVATAR avatar{};avatar.wMsg=ExternalMessage::g2c_sync_role_avatar;avatar.dwRoleID=0x100000ab;avatar.byConSlot=CONSLOT_EQUIPPED;avatar.nTemplateID=123456;avatar.byRefineFx=9;
 for(unsigned slot=0;slot<NES_VISIBLE_TOTAL;++slot){avatar.byItemSlot=static_cast<std::uint8_t>(slot);auto visual=EncodeOutbound(Bytes(avatar),"test");Check(visual.status==Status::Ok&&visual.bytes.size()==13&&Get(visual.bytes,0,2)==138&&Get(visual.bytes,2,4)==avatar.dwRoleID&&visual.bytes[6]==0&&visual.bytes[7]==slot&&Get(visual.bytes,8,4)==123456&&visual.bytes[12]==9,"visible equipment slot/refine converted to WS138");}
 avatar.byItemSlot=0;avatar.nTemplateID=0;Check(Get(EncodeOutbound(Bytes(avatar),"test").bytes,8,4)==0,"unequip clears actual visual");
 avatar.byConSlot=CONSLOT_DEFAULT;Check(EncodeOutbound(Bytes(avatar),"test").status==Status::Unsupported,"bag cannot masquerade as equipped visual");
 avatar.byConSlot=CONSLOT_EQUIPPED;avatar.byItemSlot=NES_VISIBLE_TOTAL;Check(EncodeOutbound(Bytes(avatar),"test").status==Status::Unsupported,"nonvisual slot rejected for WS138");
 for(auto packet:{Bytes(hp),Bytes(mp),Bytes(change),Bytes(avatar)}){for(std::size_t n=2;n<packet.size();++n)Check(EncodeOutbound(packet.first(n),"test").status==Status::Malformed,"truncated vital/delta/avatar rejected");auto oversized=std::vector<std::uint8_t>(packet.begin(),packet.end());oversized.push_back(0);Check(EncodeOutbound(oversized,"test").status==Status::Malformed,"trailing vital/delta/avatar rejected");}
 for(unsigned i=qssActiveBegin;i<qssActiveEnd;++i){slots.astSlot[i].wSpellID=static_cast<std::uint16_t>(2000+i);slots.astSlot[i].byLocked=i%2;}
 slots.astSlot[qssPassive1].wSpellID=9999;
 auto shiftedSlots=EncodeOutbound(Bytes(slots),"test");Check(shiftedSlots.status==Status::Ok,"mapped skill slot packet accepted");
 for(unsigned i=qssActiveBegin;i<qssActiveEnd;++i){unsigned wsSlot=8+i-qssActiveBegin;Check(Get(shiftedSlots.bytes,5+wsSlot*4,2)==2000+i&&shiftedSlots.bytes[7+wsSlot*4]==i%2,"native active slot maps to actual WS active lane");}
 for(unsigned i=4;i<8;++i)Check(Get(shiftedSlots.bytes,5+i*4,2)==0,"native passive index never pollutes WS special passive buttons");
 Check(Get(shiftedSlots.bytes,5+20*4,2)==2017&&Get(shiftedSlots.bytes,5+31*4,2)==2028,"second active row preserves independent stored skills");
 Check(at.bytes.empty()&&at.packets.size()==2&&Get(at.packets[0],0,2)==14&&Get(at.packets[1],0,2)==77,"initial attribute table precedes all delta packets with no tail bytes");
 Check(at.packets[1].size()==7&&at.packets[1][2]==16&&Get(at.packets[1],3,4)==54321,"initial maxHP delta uses actual source value");
 Check(filtered.bytes.empty()&&filtered.packets.size()==2&&Get(filtered.packets[1],0,2)==77&&filtered.packets[1][2]==16,"conflicting native attributes never generate delta packets");
 std::vector<std::uint8_t> ordered(4+3*sizeof(ExternalMessage::ATTR_DATA),0);ordered[0]=14;ordered[2]=static_cast<std::uint8_t>(ordered.size());
 for(unsigned i=0;i<3;++i){ExternalMessage::ATTR_DATA actual{};actual.byAttrID=static_cast<std::uint8_t>(18-i);actual.nAttrValue=i==0?8:i==1?0:4567;std::memcpy(ordered.data()+4+i*sizeof(actual),&actual,sizeof(actual));}
 auto orderedBatch=EncodeOutbound(ordered,"test");Check(orderedBatch.status==Status::Ok&&orderedBatch.bytes.empty()&&orderedBatch.packets.size()==4,"only actual shared records produce initial deltas");
 for(unsigned i=0;i<3;++i)Check(orderedBatch.packets[i+1].size()==7&&Get(orderedBatch.packets[i+1],0,2)==77&&orderedBatch.packets[i+1][2]==18-i&&Get(orderedBatch.packets[i+1],3,4)==(i==0?8:i==1?0:4567),"initial deltas preserve source order and true zero values");
 auto duplicate=ordered;std::memcpy(duplicate.data()+4+sizeof(ExternalMessage::ATTR_DATA),duplicate.data()+4,sizeof(ExternalMessage::ATTR_DATA));auto duplicateBatch=EncodeOutbound(duplicate,"test");Check(duplicateBatch.status==Status::Malformed&&duplicateBatch.bytes.empty()&&duplicateBatch.packets.empty(),"malformed snapshot cannot leak partial initial deltas");
 std::vector<std::uint8_t> portalRequest{22,0,21,0,0,0};
 auto portalDecoded=DecodeInbound(portalRequest);
 Check(portalDecoded.status==Status::Unsupported,"portal cannot bypass scene-scoped link mapping through generic codec");
 for(std::size_t n=2;n<portalRequest.size();++n)Check(DecodeInbound(std::span<const std::uint8_t>(portalRequest).first(n)).status==Status::Malformed,"truncated portal rejected");
 portalRequest.push_back(0);Check(DecodeInbound(portalRequest).status==Status::Malformed,"oversized portal rejected");
 for(auto packet:orderedBatch.packets)Check(ValidServerFrame(packet),"attribute frames agree with advertised client framing");
 Check(ValidServerFrame(EncodeRoleList({}).bytes),"role list agrees with advertised fixed length");
 std::vector<std::uint8_t> framedRun(12,0);framedRun[0]=47;Check(ValidServerFrame(framedRun),"run fixed length accepted");
 framedRun.pop_back();Check(!ValidServerFrame(framedRun),"short fixed frame rejected before transport");
 framedRun.resize(13);Check(!ValidServerFrame(framedRun),"long fixed frame rejected before transport");
 std::vector<std::uint8_t> framedList{17,0,4,0};Check(ValidServerFrame(framedList),"variable frame length matches header");
 framedList[2]=5;Check(!ValidServerFrame(framedList),"variable header mismatch rejected before transport");
 framedList={0,4,4,0};Check(!ValidServerFrame(framedList),"unknown out-of-range server frame rejected");
 std::vector<std::uint8_t> backToRoles{10,0,31,0,0,0};
 auto backDecoded=DecodeInbound(backToRoles);Check(backDecoded.status==Status::Ok&&backDecoded.bytes==backToRoles,"return-to-selection reaches real native logout/save business");
 backToRoles.pop_back();Check(DecodeInbound(backToRoles).status==Status::Malformed,"truncated return-to-selection rejected");
 ExternalMessage::T2C_RETURN_SELECT_ROLE returned{};returned.wMsg=1009;
 auto returnedWire=EncodeOutbound(Bytes(returned),"test");Check(returnedWire.status==Status::Ok&&returnedWire.bytes.size()==2&&ValidServerFrame(returnedWire.bytes),"only actual native return completion becomes WS1009");
 for(auto pair:std::array<std::pair<unsigned,unsigned>,2>{{{117,ExternalMessage::c2g_interact_with_npc},{119,ExternalMessage::c2g_select_dialog_option}}}){
   std::vector<std::uint8_t> npcRequest{static_cast<std::uint8_t>(pair.first),0,0x12,0x34,0x56,0x10};
   auto adapted=DecodeInbound(npcRequest);Check(adapted.status==Status::Ok&&Get(adapted.bytes,0,2)==pair.second&&Get(adapted.bytes,2,4)==0x10563412,"NPC request preserves object/option and reaches existing business");
   npcRequest.pop_back();Check(DecodeInbound(npcRequest).status==Status::Malformed,"NPC request truncation rejected");
 }
 for(unsigned id=1003;id<=1005;++id){std::vector<std::uint8_t> frame={static_cast<std::uint8_t>(id&255),static_cast<std::uint8_t>(id>>8),31,0,0,0};auto op=DecodeInbound(frame);Check(op.status==Status::Ok&&op.bytes==frame,"real role lifecycle request dispatch");}
 for(unsigned id=1006;id<=1008;++id){std::vector<std::uint8_t> frame={static_cast<std::uint8_t>(id&255),static_cast<std::uint8_t>(id>>8),31,0,0,0};auto op=EncodeOutbound(frame,"test");Check(op.status==Status::Ok&&op.bytes==frame&&ValidServerFrame(op.bytes),"real role lifecycle ACK complete framing");}
 MountState mountState;mountState.role=31;LoginAckSettings mountSettings;mountSettings.mountState=&mountState;
 for(unsigned mid:{4u,5u,6u,43u,56u,100u,101u,102u}){auto result=EncodeOutbound(std::vector<std::uint8_t>{141,0,static_cast<std::uint8_t>(mid),0,0,0},"test",mountSettings);Check(result.status==Status::Ok&&result.bytes.size()==7&&Get(result.bytes,2,4)==31&&result.bytes[6]==mid,"mount activation names the owning role and actual mount in their WS fields");}
 for(const auto& nativeMount:std::vector<std::vector<std::uint8_t>>{{28,0,6,0,1,2},{141,0,3,0,0,0},{142,0,31,0,0,0,2},{143,0,31,0,0,0},{183,0,1,251,7,31,0,0,0,2,0,0,0},{38,1,2,0,0,0,0,0,0,0}}){auto mapped=EncodeOutbound(nativeMount,"test",mountSettings);Check(mapped.status==Status::Ok&&!mapped.bytes.empty()&&ValidServerFrame(mapped.bytes),"mount outbound complete-profile framing guard");}
 std::vector<std::uint8_t> stanceDirect(15,0);stanceDirect[0]=32;stanceDirect[2]=0xa0;stanceDirect[3]=0x0f;stanceDirect[5]=31;auto stanceCast=DecodeInbound(stanceDirect);Check(stanceCast.status==Status::Ok&&Get(stanceCast.bytes,0,2)==ExternalMessage::c2g_directly_cast_spell&&Get(stanceCast.bytes,2,2)==4000,"draw/sheath direct-cast full dispatch");
 std::vector<std::uint8_t> dialog(8+7,0);dialog[0]=ExternalMessage::g2c_interact_result&255;dialog[1]=ExternalMessage::g2c_interact_result>>8;dialog[2]=static_cast<std::uint8_t>(dialog.size());dialog[4]=31;
 std::memcpy(dialog.data()+8,"<#Dft>",7);
 auto dialogWire=EncodeOutbound(dialog,"test");Check(dialogWire.status==Status::Ok&&Get(dialogWire.bytes,0,2)==167&&Get(dialogWire.bytes,4,4)==31&&ValidServerFrame(dialogWire.bytes),"real native dialog text maps to WS167 with original NPC ID");
 dialog.back()='x';Check(EncodeOutbound(dialog,"test").status==Status::Malformed,"unterminated NPC dialog rejected");
 ExternalMessage::G2C_ROLE_LEVEL_UP leveled{};leveled.wMsg=ExternalMessage::g2c_role_level_up;leveled.dwRoleID=31;leveled.byLevel=42;
 auto levelWire=EncodeOutbound(Bytes(leveled),"test");Check(levelWire.status==Status::Ok&&Get(levelWire.bytes,0,2)==74&&Get(levelWire.bytes,2,4)==31&&levelWire.bytes[6]==42&&ValidServerFrame(levelWire.bytes),"real level-up reaches WS74");
 ExternalMessage::G2C_EXP_CHANGE experience{};experience.wMsg=ExternalMessage::g2c_exp_change;experience.nExp=123456;experience.nExpChange=-7;experience.nMaxExp=234567;experience.nTodayExp=100;experience.nTodayMaxExp=10000;experience.nExtraExp=3;
 auto expWire=EncodeOutbound(Bytes(experience),"test");Check(expWire.status==Status::Ok&&Get(expWire.bytes,0,2)==75&&expWire.bytes.size()==46&&ValidServerFrame(expWire.bytes),"experience uses WS46B frame");
 Check(Get(expWire.bytes,2,4)==0xfffffff9&&Get(expWire.bytes,6,4)==100&&Get(expWire.bytes,10,4)==10000&&Get(expWire.bytes,14,4)==3&&Get(expWire.bytes,18,8)==123456&&Get(expWire.bytes,26,8)==234567,"experience preserves delta/today/limit/bonus and widens actual totals");
 Check(Get(expWire.bytes,34,4)==0&&Get(expWire.bytes,38,4)==0,"native experience does not manufacture WS awakening rewards");
 ExternalMessage::G2C_EXTRA_EXP_CHANGE bonus{};bonus.wMsg=ExternalMessage::g2c_extra_exp_change;bonus.nExtraExp=1234;
 auto bonusWire=EncodeOutbound(Bytes(bonus),"test");Check(bonusWire.status==Status::Ok&&Get(bonusWire.bytes,0,2)==76&&Get(bonusWire.bytes,2,4)==1234&&ValidServerFrame(bonusWire.bytes),"remaining bonus pool reaches WS76");
 data.dwExtraExp=1234;Check(Get(EncodeGameDataBegin(data).bytes,62,4)==1234,"initial bonus pool uses same authoritative remaining value");
 for(auto p:{Bytes(leveled),Bytes(experience),Bytes(bonus)})for(std::size_t n=2;n<p.size();++n)Check(EncodeOutbound(p.first(n),"test").status==Status::Malformed,"truncated progression update rejected");
 const std::array<std::uint8_t,6> equipRequest{44,0,1,7,0,0};
 auto equipDecoded=DecodeInbound(equipRequest);Check(equipDecoded.status==Status::Ok&&Get(equipDecoded.bytes,0,2)==ExternalMessage::c2g_move_item&&Get(equipDecoded.bytes,2,4)==Get(std::vector<std::uint8_t>(equipRequest.begin(),equipRequest.end()),2,4),"real entry routes WS equipment move to native item checks");
 ExternalMessage::G2C_ITEM_SWAP swapped{};swapped.wMsg=ExternalMessage::g2c_item_swap;swapped.bySrcConSlot=1;swapped.bySrcItemSlot=7;
 auto swapWire=EncodeOutbound(Bytes(swapped),"test");Check(swapWire.status==Status::Ok&&Get(swapWire.bytes,0,2)==129&&ValidServerFrame(swapWire.bytes),"real entry routes inventory swap response");
 ExternalMessage::G2C_SYNC_MONEY wallet{};wallet.wMsg=ExternalMessage::g2c_sync_money;wallet.allMoneys[0]=1234;wallet.allMoneys[1]=5678;
 _putenv_s("CQYH_WS_COMMERCE_ENABLED","1");
 const std::array<std::uint8_t,2> openBag{0x56,0x02};auto bagBalance=DecodeInbound(openBag);Check(bagBalance.status==Status::Ok&&Get(bagBalance.bytes,0,2)==ExternalMessage::c2m_check_real_money,"opening WS bag requests authoritative yuanbao balance");
 _putenv_s("CQYH_WS_COMMERCE_ENABLED","");
 wallet.allMoneys[3]=10000;
 auto walletWire=EncodeOutbound(Bytes(wallet),"test");Check(walletWire.status==Status::Ok&&walletWire.bytes.empty()&&walletWire.packets.size()==2&&walletWire.packets[0].size()==965&&Get(walletWire.packets[0],5,8)==1234&&Get(walletWire.packets[0],53,8)==5678&&ValidServerFrame(walletWire.packets[0])&&ValidServerFrame(walletWire.packets[1])&&Get(walletWire.packets[1],0,2)==657&&Get(walletWire.packets[1],2,4)==10000,"real entry emits twenty currency rows then authoritative yuanbao balance");
 std::vector<std::uint8_t> detailQuery(22,0);detailQuery[0]=20;detailQuery[2]=31;detailQuery[6]=0x7e;
 auto detailDecoded=DecodeInbound(detailQuery);Check(detailDecoded.status==Status::Ok&&detailDecoded.bytes.size()==22&&Get(detailDecoded.bytes,2,4)==31&&std::all_of(detailDecoded.bytes.begin()+6,detailDecoded.bytes.end(),[](auto v){return v==0;}),"real entry preserves target and requests a complete native inspect reply");
 static_assert(sizeof(ExternalMessage::ATTR_DATA)==7&&sizeof(ExternalMessage::G2C_SYNC_ROLE_ATTR_DATA)==12);
 ExternalMessage::G2C_SYNC_ROLE_ATTR_DATA detailedHeader{};detailedHeader.wMsg=34;detailedHeader.wSize=19;detailedHeader.dwRoleID=31;detailedHeader.nFatigue=9;
 ExternalMessage::ATTR_DATA detailedAttr{};detailedAttr.byAttrID=16;detailedAttr.nAttrValue=17;
 std::vector<std::uint8_t> detailed(19,0);std::memcpy(detailed.data(),&detailedHeader,sizeof(detailedHeader));std::memcpy(detailed.data()+sizeof(detailedHeader),&detailedAttr,sizeof(detailedAttr));
 auto detailWire=EncodeOutbound(detailed,"test");Check(detailWire.status==Status::Ok&&detailWire.bytes.size()==19&&detailWire.bytes[8]==9&&detailWire.bytes[12]==0&&detailWire.bytes[13]==0&&detailWire.bytes[14]==16&&Get(detailWire.bytes,15,4)==17&&ValidServerFrame(detailWire.bytes),"real detailed role reply matches actual consumer ID+2 value+3 while preserving fatigue");
 const std::array<std::uint8_t,4> usePotion{45,0,1,7};auto potionRequest=DecodeInbound(usePotion);Check(potionRequest.status==Status::Ok&&Get(potionRequest.bytes,0,2)==ExternalMessage::c2g_use_item&&potionRequest.bytes[2]==1&&potionRequest.bytes[3]==7,"real entry routes potion to native use/count/cooldown business");
 ExternalMessage::G2C_SYNC_REPUTATION relations{};relations.wMsg=ExternalMessage::g2c_sync_reputation;
 for(unsigned i=0;i<64;++i){relations.ReputationTable[i].byForceID=static_cast<UINT8>(i);relations.ReputationTable[i].shReputation=static_cast<INT16>(i==2?-10000:1);}
 auto relationsWire=EncodeOutbound(Bytes(relations),"test");Check(relationsWire.status==Status::Ok&&relationsWire.bytes.size()==338&&ValidServerFrame(relationsWire.bytes)&&relationsWire.bytes[30]==2&&Get(relationsWire.bytes,31,2)==static_cast<std::uint16_t>(-10000),"real entry supplies signed monster reputation without changing server factions");
 const std::array<std::uint8_t,2> logoutRequest{183,0};auto logout=DecodeInbound(logoutRequest);
 Check(logout.status==Status::Ok&&logout.bytes.size()==sizeof(ExternalMessage::C2G_LOGOUT)&&Get(logout.bytes,0,2)==ExternalMessage::c2g_logout,"logout reaches native delayed save path, no early ACK");
 const std::array<std::uint8_t,3> badLogout{183,0,1};Check(DecodeInbound(badLogout).status==Status::Malformed,"logout rejects extra bytes");
 ExternalMessage::G2C_LOGOUT_TIMER logoutTimer{};logoutTimer.wMsg=ExternalMessage::g2c_logout_timer;logoutTimer.byStart=1;logoutTimer.byDelayTime=5;
 auto timerWire=EncodeOutbound(Bytes(logoutTimer),"test");Check(timerWire.status==Status::Ok&&timerWire.bytes.size()==4&&Get(timerWire.bytes,0,2)==279&&timerWire.bytes[2]==1&&timerWire.bytes[3]==5&&ValidServerFrame(timerWire.bytes),"logout timer preserves authoritative delay");
 auto questCatalog=ParseNativeQuestIds("QuestTempID\tIndex\nServer\tClient\n1\tmain\n10000202\trepeat\n");
 Check(questCatalog&&questCatalog->contains(1)&&questCatalog->contains(10000202)&&!questCatalog->contains(10000280),"unconfigured swven quest280 never reaches native kick path; existing main/repeat preserved");
 Check(!ParseNativeQuestIds("Wrong\tIndex\n1\tQ\n")&&!ParseNativeQuestIds("QuestTempID\tIndex\n1\tQ\n1\tQ2\n")&&!ParseNativeQuestIds("QuestTempID\tIndex\n-1\tQ\n"),"catalog rejects wrong headers/duplicate/negative IDs");
 auto orderedQuest=ParseNativeQuestIds("Index\tPackageFolder\tQuestTempID\r\nClient\tN/A\tBoth\r\nq1\tQst\t123\r\nq2\tQst\t10000202\r\n");
 Check(orderedQuest&&orderedQuest->size()==2&&orderedQuest->contains(123),"native quest ID selected by header, not first column");
 std::string questUtf16("\xff\xfe",2);for(unsigned char c:std::string("Index\tQuestTempID\nClient\tServer\nq1\t123\n")){questUtf16.push_back(static_cast<char>(c));questUtf16.push_back(0);}
 auto wideCatalog=ParseNativeQuestIds(questUtf16);Check(wideCatalog&&wideCatalog->contains(123),"UTF16LE native quest catalogue");
 questUtf16.push_back(0);Check(!ParseNativeQuestIds(questUtf16),"truncated UTF16 table rejected");
 std::cout<<checked<<" WS protocol boundary checks passed\n";
}


