#ifdef NDEBUG
#undef NDEBUG
#endif
#include <Windows.h>
#include "std_type.h"
#include "ws_guild_protocol.h"
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
using namespace ExternalMessage;
using Bytes=std::vector<std::uint8_t>;
using guild_codec::Read;
using guild_codec::Put;
template<class T> Bytes Pack(const T& v){Bytes b(sizeof(v));std::memcpy(b.data(),&v,sizeof(v));return b;}
int main(){
 int checks=0;
 auto ok=[&](bool v){assert(v);++checks;};
 auto request=[&](unsigned ws,unsigned size,unsigned native){
  Bytes b(size,0);Put(b,0,ws,2);
  if(ws==552)Put(b,2,91,4);
  if(ws==558){b[2]=GUILD_REVERT_AGREE;Put(b,3,23,4);}
  if(ws==559)std::memcpy(b.data()+2,"invitee",8);
  if(ws==560){b[2]=GUILD_REVERT_AGREE;Put(b,3,23,4);}
  if(ws==565){Put(b,2,24,4);b[6]=GUILD_POSITION_SUBLEADER;}
  if(ws==566)Put(b,2,24,4);
  if(ws==172)b[2]=GUILD_ENTER_OWNER;
  if(ws==555||ws==556)Put(b,2,91,4);
  auto r=guild_codec::Decode(b);ok(r.status==Status::Ok&&Read(r.bytes,0,2)==native);
  for(unsigned n=2;n<size;++n)ok(guild_codec::Decode(std::span(b).first(n)).status==Status::Malformed);
  b.push_back(0);ok(guild_codec::Decode(b).status==Status::Malformed);
 };

 for(unsigned ws:{562u,563u}){Bytes b(10,0);Put(b,0,ws,2);Put(b,2,10,2);std::memcpy(b.data()+4,"hello",6);ok(guild_codec::Decode(b).status==Status::Ok);b.back()='x';ok(guild_codec::Decode(b).status==Status::Malformed);}
 for(unsigned ws:{568u,584u}){unsigned at=ws==568?4:3;Bytes b(at+25,0);Put(b,0,ws,2);if(ws==568)b[2]=GUILD_DIPLOMAT_ALLIANCE;b[at-1]=1;std::memcpy(b.data()+at,"guild",6);auto q=guild_codec::Decode(b);ok(q.status==Status::Ok&&Read(q.bytes,0,2)==c2m_guild_diplomat_app&&q.bytes[2]==(ws==568?GUILD_DIPLOMAT_ALLIANCE:GUILD_DIPLOMAT_ENEMY)&&q.bytes[3]==1);b[at-1]=5;ok(guild_codec::Decode(b).status==Status::Malformed);}
 Bytes war(27,0);Put(war,0,579,2);std::memcpy(war.data()+2,"guild",6);ok(guild_codec::Decode(war).status==Status::Ok);war.resize(26);ok(guild_codec::Decode(war).status==Status::Malformed);
 for(auto row:{std::array<unsigned,3>{569,2,c2m_guild_get_apply_union_list},std::array<unsigned,3>{574,2,c2m_guild_more_history},std::array<unsigned,3>{580,2,c2m_guild_achievement}}){request(row[0],row[1],row[2]);}
 Bytes rank(7,0);Put(rank,0,564,2);rank[2]=GUILD_CHAT_FORBID;Put(rank,3,24,4);ok(guild_codec::Decode(rank).status==Status::Ok);
 Bytes trans(6,0);Put(trans,0,567,2);Put(trans,2,24,4);ok(guild_codec::Decode(trans).status==Status::Ok);Put(trans,0,571,2);ok(guild_codec::Decode(trans).status==Status::Ok);
 Bytes unionReply(7,0);Put(unionReply,0,570,2);unionReply[2]=GUILD_REVERT_AGREE;Put(unionReply,3,91,4);ok(guild_codec::Decode(unionReply).status==Status::Ok);
 Bytes rights(5,0);Put(rights,0,572,2);rights[2]=GUILD_POSITION_SUBLEADER;Put(rights,3,0xfff,2);ok(guild_codec::Decode(rights).status==Status::Ok);Put(rights,3,0x1000,2);ok(guild_codec::Decode(rights).status==Status::Malformed);
 Bytes page(3,0);Put(page,0,164,2);ok(guild_codec::Decode(page).status==Status::Ok);page[2]=6;ok(guild_codec::Decode(page).status==Status::Malformed);
 Bytes move(6,0);Put(move,0,573,2);move[3]=55;move[4]=5;move[5]=55;ok(guild_codec::Decode(move).status==Status::Ok);move[5]=56;ok(guild_codec::Decode(move).status==Status::Malformed);
 M2C_GUILD_ADD_DIPLOMAT_NTF relation{};relation.wMsg=m2c_guild_add_diplomat_ntf;relation.byType=GUILD_DIPLOMAT_ENEMY;relation.dwGuildID=91;relation.dwLastTime=86400;std::memcpy(relation.szGuildName,"guild",6);auto relationOut=guild_codec::Encode(Pack(relation));ok(relationOut.status==Status::Ok&&relationOut.bytes.size()==38&&Read(relationOut.bytes,0,2)==609&&Read(relationOut.bytes,3,4)==91&&Read(relationOut.bytes,7,4)==86400);
 M2C_GUILD_DEMISE_NTF demise{};demise.wMsg=m2c_guild_demise_ntf;demise.dwOldLeaderID=23;demise.dwNewLeaderID=24;auto demOut=guild_codec::Encode(Pack(demise));ok(demOut.status==Status::Ok&&Read(demOut.bytes,0,2)==603&&Read(demOut.bytes,6,4)==24);
 Bytes allies(5+sizeof(APPLY_ALLIANCE_INFO),0);Put(allies,0,m2c_guild_get_apply_union_list_ack,2);Put(allies,2,unsigned(allies.size()),2);allies[4]=1;APPLY_ALLIANCE_INFO a{};a.dwGuildID=91;std::memcpy(a.szLeaderName,"leader",7);a.dwWashoutTime=123;std::memcpy(allies.data()+5,&a,sizeof(a));auto alOut=guild_codec::Encode(allies);ok(alOut.status==Status::Ok&&alOut.bytes.size()==72&&Read(alOut.bytes,0,2)==607&&Read(alOut.bytes,68,4)==123);
 request(177,2,c2m_guild_role_leave);request(561,2,c2m_disband_guild);
 request(559,34,c2m_invite_to_join_guild);request(560,7,c2m_revert_guild_invitation);
 request(565,7,c2m_guild_change_position);request(566,6,c2m_guild_banish_role);
 Bytes inv(34,0);Put(inv,0,559,2);std::memcpy(inv.data()+2,"invitee",8);
 auto converted=guild_codec::Decode(inv);ok(converted.bytes.size()==sizeof(C2M_INVITE_TO_JOIN_GUILD)&&std::memcmp(converted.bytes.data()+2,"invitee",8)==0);
 std::fill(inv.begin()+2,inv.end(),'x');ok(guild_codec::Decode(inv).status==Status::Malformed);
 Bytes reply(7,0);Put(reply,0,560,2);Put(reply,3,23,4);
 for(unsigned type:{1u,2u}){reply[2]=type;ok(guild_codec::Decode(reply).status==Status::Ok);}
 for(unsigned type:{0u,3u}){reply[2]=type;ok(guild_codec::Decode(reply).status==Status::Malformed);}
 Bytes pos(7,0);Put(pos,0,565,2);Put(pos,2,24,4);
 for(unsigned role:{2u,3u,4u,5u,6u,7u}){pos[6]=role;ok(guild_codec::Decode(pos).status==Status::Ok);}
 for(unsigned role:{0u,1u,8u}){pos[6]=role;ok(guild_codec::Decode(pos).status==Status::Malformed);}
 M2C_BE_INVITED_TO_JOIN_GUILD invitation{};invitation.wMsg=m2c_be_invited_to_join_guild;invitation.dwRoleID=23;std::memcpy(invitation.szRoleName,"leader",7);std::memcpy(invitation.szGuildName,"guild",6);
 auto output=guild_codec::Encode(Pack(invitation));ok(output.status==Status::Ok&&output.bytes.size()==63&&Read(output.bytes,0,2)==595&&Read(output.bytes,2,4)==23&&std::memcmp(output.bytes.data()+6,"leader",7)==0&&std::memcmp(output.bytes.data()+38,"guild",6)==0);
 for(unsigned type:{GUILD_REPLY_REFUSE,GUILD_REPLY_AGREE}){M2C_INVITE_TO_JOIN_GUILD_ACK ack{};ack.wMsg=m2c_invite_to_join_guild_ack;ack.byReplyType=type;std::memcpy(ack.szRoleName,"invitee",8);output=guild_codec::Encode(Pack(ack));ok(output.status==Status::Ok&&output.bytes.size()==35&&Read(output.bytes,0,2)==596&&output.bytes[2]==(type==GUILD_REPLY_AGREE?1:2)&&std::memcmp(output.bytes.data()+3,"invitee",8)==0);}
 M2C_GUILD_CHANGE_POSITION_NTF changed{};changed.wMsg=m2c_guild_change_position_ntf;changed.dwRoleID=24;changed.byPosition=GUILD_POSITION_SUBLEADER;output=guild_codec::Encode(Pack(changed));ok(output.status==Status::Ok&&Read(output.bytes,0,2)==600&&Read(output.bytes,2,4)==24&&output.bytes[6]==GUILD_POSITION_SUBLEADER);
 M2C_GUILD_ROLE_LEAVE_NTF removed{};removed.wMsg=m2c_guild_role_leave_ntf;removed.dwRoleID=24;output=guild_codec::Encode(Pack(removed));ok(output.status==Status::Ok&&Read(output.bytes,0,2)==601&&Read(output.bytes,2,4)==24);
 request(163,6,c2g_guild_contribute_fund);request(172,7,c2g_guild_enter_map);
 request(552,10,c2m_query_guild_name);request(553,7,c2m_view_guild_list);
 request(554,2,c2m_more_guild_info);request(555,31,c2m_find_guild);
 request(556,31,c2m_apply_to_join_guild);request(557,2,c2m_get_apply_guild_list);request(558,7,c2m_revert_guild_apply);
 Bytes gift(23,0);Put(gift,0,176,2);Put(gift,2,unsigned(gift.size()),2);gift[4]=0;Put(gift,5,20000,4);Put(gift,13,2,2);Put(gift,15,23,4);Put(gift,19,24,4);
 auto giftAck=guild_codec::Decode(gift);ok(giftAck.status==Status::Ok&&Read(giftAck.bytes,0,2)==511&&Read(giftAck.bytes,4,2)==176&&Read(giftAck.bytes,7,4)==20000&&Read(giftAck.bytes,15,2)==2&&Read(giftAck.bytes,17,4)==23&&Read(giftAck.bytes,21,4)==24);
 gift.push_back(0);ok(guild_codec::Decode(gift).status==Status::Malformed);gift.pop_back();Put(gift,5,3,4);ok(guild_codec::Decode(gift).status==Status::Malformed);
 Bytes name(31,0);Put(name,0,556,2);std::memcpy(name.data()+6,"guild",6);
 auto r=guild_codec::Decode(name);ok(r.status==Status::Ok&&Read(r.bytes,2,4)==0&&std::memcmp(r.bytes.data()+6,"guild",6)==0);
 std::fill(name.begin()+6,name.end(),'x');ok(guild_codec::Decode(name).status==Status::Malformed);
 Bytes amount(6,0);Put(amount,0,163,2);Put(amount,2,0xffffffff,4);ok(guild_codec::Decode(amount).status==Status::Malformed);
 M2C_QUERY_GUILD_NAME_ACK answer{};answer.wMsg=m2c_query_guild_name_ack;answer.dwGuildID=91;std::memcpy(answer.szGuildName,"guild",6);answer.dwLeaderID=23;answer.byMainLevel=2;
 r=guild_codec::Encode(Pack(answer));ok(r.status==Status::Ok&&r.bytes.size()==48&&Read(r.bytes,0,2)==583&&Read(r.bytes,2,4)==91&&r.bytes[40]==2&&r.bytes[46]==1);
 GUILD_VIEW_SUMMARY summary{};summary.dwGuildID=91;std::memcpy(summary.szGuildName,"guild",6);std::memcpy(summary.szLeaderName,"leader",7);summary.byGuildLevel=2;summary.byCurrentMemberCount=3;summary.dwCreateTime=12345;
 for(unsigned count: {0u,1u,12u}){
  Bytes b(sizeof(M2C_VIEW_GUILD_LIST_ACK)+count*sizeof(summary),0);Put(b,0,m2c_view_guild_list_ack,2);Put(b,2,unsigned(b.size()),2);b[4]=GUILD_VIEW_DOWN;b[5]=std::uint8_t(count);
  for(unsigned i=0;i<count;++i){summary.dwGuildID=91+i;std::memcpy(b.data()+6+i*sizeof(summary),&summary,sizeof(summary));}
  r=guild_codec::Encode(b);ok(r.status==Status::Ok&&r.bytes.size()==6+count*229&&Read(r.bytes,0,2)==585&&r.bytes[5]==count);
  for(unsigned i=0;i<count;++i)ok(Read(r.bytes,6+i*229,4)==91+i&&Read(r.bytes,6+i*229+99,4)==12345);
  b.pop_back();ok(guild_codec::Encode(b).status==Status::Malformed);
 }
 M2C_FIND_GUILD_ACK find{};find.wMsg=m2c_find_guild_ack;find.data=summary;r=guild_codec::Encode(Pack(find));ok(r.status==Status::Ok&&r.bytes.size()==231&&Read(r.bytes,0,2)==587);
 G2C_GUILD_CONTRIBUTE_ACK donated{};donated.wMsg=g2c_guild_contribute_ack;donated.nMoney=1234;donated.nContribution=1234;
 r=guild_codec::Encode(Pack(donated));ok(r.status==Status::Ok&&r.bytes.size()==10&&Read(r.bytes,0,2)==226&&Read(r.bytes,2,4)==1234&&Read(r.bytes,6,4)==1234);
 M2C_GUILD_ATTR_MODIFY_NTF funds{};funds.wMsg=m2c_guild_attr_modify_ntf;funds.nGuildAttrType=GUILD_ATTR_MONEY;funds.dwGuildAttrValue=1234;
 r=guild_codec::Encode(Pack(funds));ok(r.status==Status::Ok&&Read(r.bytes,0,2)==605&&Read(r.bytes,6,4)==1234);
 M2C_APPLY_TO_JOIN_GUILD_ACK applied{};applied.wMsg=m2c_apply_to_join_guild_ack;applied.dwGuildID=91;
 r=guild_codec::Encode(Pack(applied));ok(r.status==Status::Ok&&Read(r.bytes,0,2)==589&&Read(r.bytes,2,4)==91);
 for(unsigned count:{0u,1u}){
  Bytes b(sizeof(M2C_GET_APPLY_GUILD_LIST_ACK)+count*sizeof(GUILD_APPLICANT_INFO),0);Put(b,0,m2c_get_apply_guild_list_ack,2);Put(b,2,unsigned(b.size()),2);Put(b,4,count,2);
  r=guild_codec::Encode(b);ok(r.status==Status::Ok&&Read(r.bytes,0,2)==590&&Read(r.bytes,4,2)==count);
 }
 M2C_DISBAND_GUILD_NTF dissolved{};dissolved.wMsg=m2c_disband_guild_ntf;r=guild_codec::Encode(Pack(dissolved));ok(r.status==Status::Ok&&r.bytes.size()==2&&Read(r.bytes,0,2)==597);
 M2C_GUILD_ROLE_LEAVE_ACK leave{};leave.wMsg=m2c_guild_role_leave_ack;leave.byLeaveType=GUILD_LEAVE_ACTIVE;r=guild_codec::Encode(Pack(leave));ok(r.status==Status::Ok&&r.bytes.size()==3&&Read(r.bytes,0,2)==602&&r.bytes[2]==GUILD_LEAVE_ACTIVE);

 InventorySettings fixture{[](std::span<const std::uint8_t> raw,std::size_t& used){used=1;return Result{Status::Ok,Bytes(38,raw[0])};}};
 Bytes stored(7+sizeof(GUILD_STORAGE_ITEM_INFO),0);Put(stored,0,m2c_guild_view_storage_ack,2);Put(stored,2,unsigned(stored.size()),2);stored[4]=2;Put(stored,5,1,2);stored[7]=2;stored[8]=55;stored[9]=7;auto storedOut=guild_codec::Encode(stored,fixture);ok(storedOut.status==Status::Ok&&storedOut.bytes.size()==202&&storedOut.bytes[4]==2&&storedOut.bytes[8]==55&&storedOut.bytes[9]==7);stored.pop_back();ok(guild_codec::Encode(stored,fixture).status==Status::Malformed);

 Bytes cancel(6,0);Put(cancel,0,582,2);Put(cancel,2,91,4);auto cancelOut=guild_codec::Decode(cancel);ok(cancelOut.status==Status::Ok&&Read(cancelOut.bytes,0,2)==850&&Read(cancelOut.bytes,4,2)==582&&Read(cancelOut.bytes,6,4)==91);
 Bytes cancelReply(7,0);Put(cancelReply,0,583,2);Put(cancelReply,3,91,4);for(unsigned type:{1u,2u}){cancelReply[2]=type;ok(guild_codec::Decode(cancelReply).status==Status::Ok);}cancelReply[2]=0;ok(guild_codec::Decode(cancelReply).status==Status::Malformed);
 Bytes warQuery(3,0);Put(warQuery,0,178,2);ok(guild_codec::Decode(warQuery).status==Status::Ok);
 Bytes cancelled(14,0);Put(cancelled,0,850,2);Put(cancelled,2,14,2);Put(cancelled,4,641,2);Put(cancelled,6,1,4);Put(cancelled,10,91,4);auto cancelledOut=guild_codec::Encode(cancelled);ok(cancelledOut.status==Status::Ok&&cancelledOut.bytes.size()==10&&Read(cancelledOut.bytes,0,2)==641&&Read(cancelledOut.bytes,6,4)==91);
 std::cout<<"GUILD_PROTOCOL_CHECKS="<<checks<<'\n';
}
