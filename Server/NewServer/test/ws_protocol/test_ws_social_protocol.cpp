#ifdef NDEBUG
#undef NDEBUG
#endif
#include <Windows.h>
#include "std_type.h"
#include "ws_social_protocol.h"
#include "ws_team_protocol.h"
#include "ws_rank_protocol.h"
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
using namespace ExternalMessage;
using Bytes=std::vector<std::uint8_t>;
template<class T> Bytes Pack(const T& v){Bytes b(sizeof(v));std::memcpy(b.data(),&v,sizeof(v));return b;}
unsigned U(const Bytes& b,unsigned at,unsigned n=2){return social_codec::Read(b,at,n);}
void Put(Bytes& b,unsigned at,unsigned v,unsigned n=2){social_codec::Put(b,at,v,n);}
int main(){
 Bytes friendRequest(38,0);Put(friendRequest,0,522);Put(friendRequest,2,1234,4);std::memcpy(friendRequest.data()+6,"friend",6);
 auto r=social_codec::Decode(friendRequest);assert(r.status==Status::Ok&&r.bytes.size()==sizeof(C2M_FRIEND_ADD)&&U(r.bytes,0)==c2m_friend_add&&U(r.bytes,2,4)==1234);
 for(unsigned size=0;size<38;++size)assert(social_codec::Decode(std::span(friendRequest).first(size)).status!=Status::Ok);
 std::fill(friendRequest.begin()+6,friendRequest.end(),'a');assert(social_codec::Decode(friendRequest).status==Status::Malformed);
 // Reference variable547: receiver@4, subject@36, payload length@97.
 Bytes mail(107,0);Put(mail,0,547);Put(mail,2,unsigned(mail.size()));std::memcpy(mail.data()+4,"friend",6);std::memcpy(mail.data()+36,"title",5);Put(mail,97,6,4);std::memcpy(mail.data()+101,"hello",5);
 r=social_codec::Decode(mail);assert(r.status==Status::Ok&&U(r.bytes,0)==c2m_mail_write&&U(r.bytes,2)==r.bytes.size());
 C2M_MAIL_WRITE head{};std::memcpy(&head,r.bytes.data(),sizeof(head));assert(std::strcmp(head.szRoleName,"friend")==0&&std::strcmp(head.szMailSubject,"title")==0&&head.dwMailContentLen==6&&std::strcmp(reinterpret_cast<char*>(r.bytes.data()+sizeof(head)),"hello")==0);
 for(unsigned size=2;size<mail.size();++size)assert(social_codec::Decode(std::span(mail).first(size)).status==Status::Malformed);
 mail.back()='x';assert(social_codec::Decode(mail).status==Status::Malformed);
 InventorySettings cfg{};
 M2C_FRIEND_INFO_CHANGE changed{};changed.wMsg=m2c_friend_info_change;changed.stFriendInfo.dwRoleID=1234;changed.stFriendInfo.byClass=6;changed.stFriendInfo.bySex=2;std::memcpy(changed.stFriendInfo.szRoleName,"friend",6);
 changed.stFriendInfo.nSceneTempID=255;changed.stFriendInfo.bySceneTempID=254;changed.stFriendInfo.wIntimacy=65535;
 r=social_codec::Encode(Pack(changed),cfg);assert(r.status==Status::Ok&&r.bytes.size()==82&&U(r.bytes,0)==532&&r.bytes[75]==6&&r.bytes[76]==2&&U(r.bytes,2,4)==1234);
 assert(std::all_of(r.bytes.begin()+78,r.bytes.end(),[](auto x){return x==0;}));
 M2C_FRIEND_ADD added{};added.wMsg=m2c_friend_add;added.dwRoleID=1234;added.bMutual=1;std::memcpy(added.szRoleName,"friend",6);r=social_codec::Encode(Pack(added),cfg);assert(r.bytes.size()==39&&U(r.bytes,0)==533&&r.bytes[38]==1);
 Bytes list(6+sizeof(FRIEND_INFO_WITH_GROUP),0);Put(list,0,m2c_friend_list);Put(list,2,unsigned(list.size()));list[5]=1;FRIEND_INFO_WITH_GROUP member{};member.stFriendInfo=changed.stFriendInfo;member.byGroup=2;member.bMutual=1;std::memcpy(list.data()+6,&member,sizeof(member));r=social_codec::Encode(list,cfg);assert(r.bytes.size()==88&&U(r.bytes,0)==531&&r.bytes[5]==1&&r.bytes[86]==2&&r.bytes[87]==1);
 for(unsigned id=147;id<=154;++id){Bytes q(id<=150?6:2,0);Put(q,0,id);if(id<150)Put(q,2,1,4);auto v=social_codec::Decode(q);assert(v.status==Status::Ok);q.push_back(0);assert(social_codec::Decode(q).status==Status::Malformed);}
 Bytes offer{150,0,6,1,1,0};assert(social_codec::Decode(offer).status==Status::Malformed);offer[2]=0;offer[3]=2;assert(social_codec::Decode(offer).status==Status::Malformed);
 M2C_TEAM_SYNC_TEAM_INFO team{};team.wMsg=m2c_team_sync_team_info;team.dwTeamID=123;r=team_codec::Encode(Pack(team));assert(r.status==Status::Ok&&r.bytes.size()==43&&U(r.bytes,0)==526);
 for(unsigned id:{513u,515u}){C2M_QUERY_ROLE_INFO q{};q.wMsg=static_cast<UINT16>(id);q.dwRoleID=123;q.dwCRC=456;r=rank_codec::Decode(Pack(q));assert(r.status==Status::Ok&&U(r.bytes,0)==c2m_query_role_info&&U(r.bytes,6,4)==0);}
 M2C_MAIL_WRITE_SUCCESS sent{};sent.wMsg=m2c_mail_write_success;r=social_codec::Encode(Pack(sent),cfg);assert(r.status==Status::Ok&&r.bytes.size()==2&&U(r.bytes,0)==574);
 std::cout<<"Social wire contract, truncated payload, native routing and reference field-offset checks passed\n";
}
