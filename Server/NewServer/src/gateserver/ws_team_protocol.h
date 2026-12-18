#pragma once
#include "ws_protocol.h"
#include "c2m_message.h"
#include "m2c_message.h"
#include "g2c_message.h"
#include <algorithm>
#include <cstring>
namespace cqyh::ws { namespace team_codec {
inline unsigned Read16(std::span<const std::uint8_t> p){return p[0]|unsigned(p[1])<<8;}
inline unsigned Read32(std::span<const std::uint8_t> p,unsigned o){return p[o]|unsigned(p[o+1])<<8|unsigned(p[o+2])<<16|unsigned(p[o+3])<<24;}
inline void Put16(std::vector<std::uint8_t>& p,unsigned id){p[0]=std::uint8_t(id);p[1]=std::uint8_t(id>>8);}
inline Result Bad(){return {Status::Malformed,{}};}
inline Result No(){return {Status::Unsupported,{}};}
inline Result Good(std::vector<std::uint8_t> p){return {Status::Ok,std::move(p)};}
inline Result Decode(std::span<const std::uint8_t> p){
 if(p.size()<2)return Bad();const auto id=Read16(p);
 if(id==516||id==521){
  if(p.size()!=(id==516?6u:7u)||!Read32(p,2))return Bad();
  const unsigned assign=id==516?1:p[6];if(assign<1||assign>3)return Bad();
  std::vector<std::uint8_t> b(7);std::copy_n(p.begin(),6,b.begin());Put16(b,ExternalMessage::c2m_team_invite);b[6]=std::uint8_t(assign);return Good(std::move(b));
 }
 if(id==238){
  if(p.size()!=8||!Read32(p,2)||p[6]>1||p[7]>1)return Bad();
  std::vector<std::uint8_t>b(p.begin(),p.end());Put16(b,ExternalMessage::c2m_team_answer);return Good(std::move(b));
 }
 if(id==517||id==520){
  if(p.size()!=6||!Read32(p,2))return Bad();
  std::vector<std::uint8_t>b(p.begin(),p.end());Put16(b,id==517?ExternalMessage::c2m_team_leave:ExternalMessage::c2m_team_query);return Good(std::move(b));
 }
 if(id==519){
  static_assert(sizeof(ExternalMessage::C2M_TEAM_CHANGEINFO)==44);
  if(p.size()!=44||!Read32(p,8))return Bad();
  // WS519 is leader transfer, not the native full-team-settings editor.
  // Reserved zero bytes must not disconnect the requester or reset loot rules.
  ExternalMessage::C2M_TEAM_CHANGEINFO q{};q.wMsg=ExternalMessage::c2m_team_changeinfo;
  q.nTeamMemberLimit=-1; // Gate-only transfer sentinel, resolved by Manage.
  q.dwLeadID=Read32(p,8);
  std::vector<std::uint8_t>b(sizeof(q));std::memcpy(b.data(),&q,sizeof(q));return Good(std::move(b));
 }
 return No();
}
inline Result Encode(std::span<const std::uint8_t> p){
 if(p.size()<2)return Bad();const auto id=Read16(p);using namespace ExternalMessage;
 if(id==m2c_team_answer){
  static_assert(sizeof(M2C_TEAM_ANSWER)==32);
  if(p.size()!=sizeof(M2C_TEAM_ANSWER)||!Read32(p,2)||p[6]>1)return Bad();
  std::vector<std::uint8_t>b(40,0);std::copy_n(p.begin(),7,b.begin());
  // Native invite has no class field. Byte7 stays reserved; roster members
  // carry their actual class. Do not reinterpret the first name byte as class.
  std::copy(p.begin()+7,p.end(),b.begin()+8);return Good(std::move(b));
 }
 if(id==m2c_team_join){
  static_assert(sizeof(M2C_TEAM_JOIN)==55);static_assert(sizeof(TEAM_MEMBER_BASEINFO)==32);
  if(p.size()<55||Read16(p.subspan(2))!=p.size()||!Read32(p,4)||p[49]<1||p[49]>20||p.size()!=55u+sizeof(TEAM_MEMBER_BASEINFO)*p[49])return Bad();
  std::vector<std::uint8_t>b(55+39*p[49],0);std::copy_n(p.begin(),55,b.begin());Put16(b,516);b[2]=std::uint8_t(b.size());b[3]=std::uint8_t(b.size()>>8);b[50]=0;std::fill(b.begin()+51,b.begin()+55,0);
  for(unsigned i=0;i<p[49];++i){TEAM_MEMBER_BASEINFO member{};std::memcpy(&member,p.data()+55+i*sizeof(member),sizeof(member));
   if(!member.dwRoleID||member.bySex<1||member.bySex>2||member.byClass>6||member.byState>1)return Bad();
   const unsigned at=55+39*i;std::memcpy(b.data()+at,&member.dwRoleID,4);std::copy_n(reinterpret_cast<const std::uint8_t*>(member.szRoleName),sizeof(member.szRoleName),b.begin()+at+4);
   b[at+36]=member.bySex;b[at+37]=member.byClass;b[at+38]=member.byState?3:0;
  }
  return Good(std::move(b));
 }
 if(id==m2c_team_add_member){
  if(p.size()!=sizeof(M2C_TEAM_ADD_MEMBER))return Bad();M2C_TEAM_ADD_MEMBER data{};std::memcpy(&data,p.data(),sizeof(data));const auto& member=data.stAddMember;
  if(!data.dwTeamID||!member.dwRoleID||member.bySex<1||member.bySex>2||member.byClass>6||member.byState>1)return Bad();
  std::vector<std::uint8_t>b(45,0);std::copy_n(p.begin(),6,b.begin());std::memcpy(b.data()+6,&member.dwRoleID,4);std::copy_n(reinterpret_cast<const std::uint8_t*>(member.szRoleName),sizeof(member.szRoleName),b.begin()+10);
  b[42]=member.bySex;b[43]=member.byClass;b[44]=member.byState?3:0;return Good(std::move(b));
 }
 if(id==m2c_team_changeinfo){
  static_assert(sizeof(M2C_TEAM_CHANGEINFO)==52);if(p.size()!=52)return Bad();
  std::vector<std::uint8_t>b(52,0);std::copy(p.begin(),p.end(),b.begin());return Good(std::move(b));
 }
 if(id==m2c_team_sync_memberinfo){
  static_assert(sizeof(M2C_TEAM_SYNC_MEMBERINFO)==50);if(p.size()!=50)return Bad();
  std::vector<std::uint8_t>b(p.begin(),p.end());b.push_back(0);return Good(std::move(b));
 }
 if(id==m2c_team_sync_memberstate){
  if(p.size()!=sizeof(M2C_TEAM_SYNC_MEMBERSTATE)||p.back()>1)return Bad();
  std::vector<std::uint8_t>b(p.begin(),p.end());if(b.back())b.back()=3;return Good(std::move(b));
 }
 unsigned size=0;
 if(id==m2c_team_leave)size=sizeof(M2C_TEAM_LEAVE);
 else if(id==m2c_team_remove_member)size=sizeof(M2C_TEAM_REMOVE_MEMBER);
 else if(id==m2c_team_sync_team_info){if(p.size()!=sizeof(M2C_TEAM_SYNC_TEAM_INFO))return Bad();std::vector<std::uint8_t>b(p.begin(),p.end());Put16(b,526);return Good(std::move(b));}
 else if(id==m2c_error_notify)size=sizeof(M2C_ERROR_NOTIFY);
 else if(id==g2c_sync_role_team){if(p.size()!=sizeof(G2C_SYNC_ROLE_TEAM))return Bad();std::vector<std::uint8_t>b(p.begin(),p.end());Put16(b,197);return Good(std::move(b));}
 else return No();
 if(p.size()!=size)return Bad();return Good(std::vector<std::uint8_t>(p.begin(),p.end()));
}
}}
