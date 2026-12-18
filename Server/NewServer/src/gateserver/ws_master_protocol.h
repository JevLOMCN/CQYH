#pragma once
#include "ws_protocol.h"
#include "c2m_message.h"
#include "m2c_message.h"
#include <cstring>
namespace cqyh::ws::master_codec {
inline unsigned Read(std::span<const std::uint8_t> p,unsigned o,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(p[o+i])<<(8*i);return v;}
inline Result Bad(){return {Status::Malformed,{}};}
inline Result No(){return {Status::Unsupported,{}};}
inline Result Remap(std::span<const std::uint8_t> p,unsigned id){std::vector<std::uint8_t>b(p.begin(),p.end());b[0]=std::uint8_t(id);b[1]=std::uint8_t(id>>8);return {Status::Ok,std::move(b)};}
inline Result Decode(std::span<const std::uint8_t> p){
 if(p.size()<2)return Bad();using namespace ExternalMessage;unsigned native=0,size=0;
 switch(Read(p,0,2)){
 case 531:native=c2m_master_teacher_ignore;size=6;break;
 case 532:native=c2m_master_get_recruit_list;size=2;break;
 case 533:native=c2m_master_get_solo_list;size=2;break;
 case 534:native=c2m_master_stud_submit_app;size=6;break;
 case 535:native=c2m_master_agree_stud_app;size=6;break;
 case 536:native=c2m_master_refuse_stud_app;size=6;break;
 case 538:native=c2m_master_teacher_submit_app;size=7;break;
 case 539:native=c2m_master_agree_teacher_app;size=6;break;
 case 540:native=c2m_master_refuse_teacher_app;size=6;break;
 case 542:native=c2m_master_leave_teacher;size=2;break;
 case 543:native=c2m_master_fire_stud;size=6;break;
 case 544:native=c2m_master_info;size=2;break;
 case 546:native=c2m_master_grad;size=2;break;
 default:return No();
 }
 if(p.size()!=size)return Bad();
 if(size==6&&!Read(p,2,4))return Bad();
 if(size==7&&(!Read(p,3,4)||p[2]>1))return Bad();
 return Remap(p,native);
}
inline Result Encode(std::span<const std::uint8_t> p){
 if(p.size()<2)return Bad();using namespace ExternalMessage;unsigned ws=0,size=0;
 switch(Read(p,0,2)){
 case m2c_master_twitter_ack:static_assert(sizeof(M2C_MASTER_TWITTER_ACK)==3);ws=544;size=3;break;
 case m2c_master_hello_teacher:static_assert(sizeof(M2C_MASTER_HELLO_TEACHER)==7);ws=545;size=7;break;
 case m2c_master_sync_lvl:static_assert(sizeof(M2C_MASTER_SYNC_LVL)==7);ws=549;size=7;break;
 case m2c_master_stud_submit_app_ack:static_assert(sizeof(M2C_MASTER_STUD_SUBMIT_APP_ACK)==6);ws=550;size=6;break;
 case m2c_master_stud_submit_app_ntf:static_assert(sizeof(M2C_MASTER_STUD_SUBMIT_APP_NTF)==6);ws=551;size=6;break;
 case m2c_master_agree_stud_app_ack:static_assert(sizeof(M2C_MASTER_AGREE_STUD_APP_ACK)==6);ws=552;size=6;break;
 case m2c_master_refuse_stud_app_ack:static_assert(sizeof(M2C_MASTER_REFUSE_STUD_APP_ACK)==6);ws=553;size=6;break;
 case m2c_master_refuse_stud_app_ntf:static_assert(sizeof(M2C_MASTER_REFUSE_STUD_APP_NTF)==6);ws=554;size=6;break;
 case m2c_master_teacher_submit_app_ack:static_assert(sizeof(M2C_MASTER_TEACHER_SUBMIT_APP_ACK)==6);ws=557;size=6;break;
 case m2c_master_teacher_submit_app_ntf:static_assert(sizeof(M2C_MASTER_TEACHER_SUBMIT_APP_NTF)==12);ws=558;size=12;break;
 case m2c_master_agree_teacher_app_ack:static_assert(sizeof(M2C_MASTER_AGREE_TEACHER_APP_ACK)==6);ws=559;size=6;break;
 case m2c_master_refuse_teacher_app_ack:static_assert(sizeof(M2C_MASTER_REFUSE_TEACHER_APP_ACK)==6);ws=560;size=6;break;
 case m2c_master_refuse_teacher_app_ntf:static_assert(sizeof(M2C_MASTER_REFUSE_TEACHER_APP_NTF)==6);ws=561;size=6;break;
 case m2c_master_leave_teacher_ack:static_assert(sizeof(M2C_MASTER_LEAVE_TEACHER_ACK)==2);ws=564;size=2;break;
 case m2c_master_leave_teacher_ntf:static_assert(sizeof(M2C_MASTER_LEAVE_TEACHER_NTF)==6);ws=565;size=6;break;
 case m2c_master_fire_student_ack:static_assert(sizeof(M2C_MASTER_FIRE_STUDENT_ACK)==6);ws=566;size=6;break;
 case m2c_master_fire_student_ntf:static_assert(sizeof(M2C_MASTER_FIRE_STUDENT_NTF)==6);ws=567;size=6;break;
 case m2c_master_add_student_ntf:static_assert(sizeof(M2C_MASTER_ADD_STUDENT_NTF)==6);ws=568;size=6;break;
 case m2c_master_del_student_ntf:static_assert(sizeof(M2C_MASTER_DEL_STUDENT_NTF)==6);ws=569;size=6;break;
 case m2c_master_clear_info:static_assert(sizeof(M2C_MASTER_CLEAR_INFO)==2);ws=570;size=2;break;
 case m2c_master_cz_level:static_assert(sizeof(M2C_MASTER_CZ_LEVEL)==7);ws=571;size=7;break;
 case m2c_master_cz_ack:static_assert(sizeof(M2C_MASTER_CZ_ACK)==6);ws=572;size=6;break;
 case m2c_master_grad:static_assert(sizeof(M2C_MASTER_GRAD)==6);ws=573;size=6;break;
 case m2c_master_recruit_list:
  if(p.size()<5||Read(p,2,2)!=p.size()||p.size()!=sizeof(M2C_MASTER_RECRUIT_LIST)+p[4]*sizeof(M2C_MASTER_RECRUIT_LIST::RECRUIT_MASTER_INFO))return Bad();return Remap(p,546);
 case m2c_master_get_solo_list_ack:
  if(p.size()<5||Read(p,2,2)!=p.size()||p.size()!=sizeof(M2C_MASTER_GET_SOLO_LIST_ACK)+p[4]*sizeof(M2C_MASTER_GET_SOLO_LIST_ACK::MASTER_SOLO_INFO))return Bad();return Remap(p,547);
 case m2c_master_info:
  if(p.size()<10||Read(p,2,2)!=p.size()||p.size()!=sizeof(M2C_MASTER_INFO)+p[9]*sizeof(MASTER_STUDENT_INFO))return Bad();return Remap(p,548);
 default:return No();
 }
 if(p.size()!=size)return Bad();return Remap(p,ws);
}
}
