#pragma once
#include "ws_social_protocol.h"

namespace cqyh::ws::guild_codec {
using Bytes=std::vector<std::uint8_t>;
using social_codec::Read;
using social_codec::Put;
using social_codec::Bad;
using social_codec::No;
using social_codec::Good;
using social_codec::Remap;

inline Result Envelope(std::span<const std::uint8_t> p) {
    Bytes b(p.size()+4,0);Put(b,0,850,2);Put(b,2,unsigned(b.size()),2);Put(b,4,Read(p,0,2),2);
    std::copy(p.begin()+2,p.end(),b.begin()+6);return Good(std::move(b));
}

inline Result Decode(std::span<const std::uint8_t> p) {
    using namespace ExternalMessage;
    if(p.size()<2)return Bad();const auto id=Read(p,0,2);
    if(id==178) {if(p.size()!=3)return Bad();return Envelope(p);}
    if(id==582||id==583) {if(p.size()!=(id==582?6:7)||!Read(p,id==582?2:3,4)||(id==583&&p[2]!=1&&p[2]!=2))return Bad();return Envelope(p);}
    if(id==167) {if(p.size()!=sizeof(C2G_GUILD_CREATE_BUILDING))return Bad();return Remap(p,c2g_guild_create_building);}
    if(id==168) {if(p.size()!=sizeof(C2G_GUILD_UPGRADE_BUILDING))return Bad();return Remap(p,c2g_guild_upgrade_building);}
    if(id==169) {if(p.size()!=sizeof(C2G_GUILD_DEL_BUILDING))return Bad();return Remap(p,c2g_guild_del_building);}
    if(id==164) {if(p.size()!=3||p[2]>=GUILD_STORAGE_MAX_TAG_NUM)return Bad();return Remap(p,c2g_guild_view_storage);}
    if(id==165||id==166) {
        if(p.size()!=8)return Bad();
        const unsigned page=id==165?p[6]:p[2],slot=id==165?p[7]:p[3];
        if(page>=GUILD_STORAGE_MAX_TAG_NUM||slot>=GUILD_STORAGE_MAX_ITEM_NUM_PER_TAG)return Bad();
        // The native item-container/slot are 16-bit fields, unchanged by WS.
        return Remap(p,id==165?c2g_guild_push_item:c2g_guild_pop_item);
    }
    if(id==562||id==563) {
        // Variable WS frames carry size at 2 and zero-terminated text at 4.
        const auto cap=id==562?GUILD_NOTICE_LEN:GUILD_ANNOUNCE_LEN;
        if(p.size()<5||Read(p,2,2)!=p.size()||p.size()>4+cap||p.back()!=0)return Bad();
        if(std::find(p.begin()+4,p.end()-1,0)!=p.end()-1)return Bad();
        return Remap(p,id==562?c2m_guild_notice_change:c2m_guild_announce_change);
    }
    if(id==564) {if(p.size()!=7||!Read(p,3,4)||(p[2]!=GUILD_CHAT_FORBID&&p[2]!=GUILD_CHAT_UNFORBID))return Bad();return Remap(p,c2m_guild_forbid_chat);}
    if(id==567||id==571) {if(p.size()!=6||!Read(p,2,4))return Bad();return Remap(p,id==567?c2m_guild_demise:c2m_guild_cancel_alliance);}
    if(id==568||id==584) {
        const auto nameAt=id==568?4u:3u;
        if(p.size()!=nameAt+25)return Bad();
        C2M_GUILD_DIPLOMAT_APP v{};v.wMsg=c2m_guild_diplomat_app;v.byOpType=id==568?p[2]:GUILD_DIPLOMAT_ENEMY;v.byTimeType=p[nameAt-1];
        if((v.byOpType!=GUILD_DIPLOMAT_ALLIANCE&&v.byOpType!=GUILD_DIPLOMAT_ENEMY)||v.byTimeType<=GUILD_DIPLOMAT_TIME_BEGIN||v.byTimeType>=GUILD_DIPLOMAT_TIME_END)return Bad();
        if(!social_codec::Name(p.subspan(nameAt,25),v.szGuildName,sizeof(v.szGuildName)))return Bad();
        Bytes b(sizeof(v));std::memcpy(b.data(),&v,sizeof(v));return Good(std::move(b));
    }
    if(id==569||id==574||id==580) {
        if(p.size()!=2)return Bad();return Remap(p,id==569?c2m_guild_get_apply_union_list:id==574?c2m_guild_more_history:c2m_guild_achievement);
    }
    if(id==570) {if(p.size()!=7||!Read(p,3,4)||(p[2]!=GUILD_REVERT_REFUSE&&p[2]!=GUILD_REVERT_AGREE))return Bad();return Remap(p,c2m_guild_reply_union_app);}
    if(id==572) {if(p.size()!=5||p[2]<GUILD_POSITION_LEADER||p[2]>=GUILD_POSITION_TOTAL||(Read(p,3,2)&~0xfffu))return Bad();return Remap(p,c2m_guild_change_storage_right);}
    if(id==573) {if(p.size()!=6||p[2]>=GUILD_STORAGE_MAX_TAG_NUM||p[4]>=GUILD_STORAGE_MAX_TAG_NUM||p[3]>=GUILD_STORAGE_MAX_ITEM_NUM_PER_TAG||p[5]>=GUILD_STORAGE_MAX_ITEM_NUM_PER_TAG)return Bad();return Remap(p,c2m_guild_move_item);}
    if(id==579) {
        if(p.size()!=27)return Bad();C2M_GUILD_DECLARE_WAR v{};v.wMsg=c2m_guild_declare_war;
        if(!social_codec::Name(p.subspan(2,25),v.szGuildName,sizeof(v.szGuildName)))return Bad();Bytes b(sizeof(v));std::memcpy(b.data(),&v,sizeof(v));return Good(std::move(b));
    }
    if(id==581) {if(p.size()!=6||!Read(p,2,4))return Bad();return Remap(p,c2m_guild_activity);}
    if(id==559) {
        if(p.size()!=34)return Bad();C2M_INVITE_TO_JOIN_GUILD v{};v.wMsg=c2m_invite_to_join_guild;
        if(!social_codec::Name(p.subspan(2,32),v.szRoleName,sizeof(v.szRoleName)))return Bad();
        Bytes b(sizeof(v));std::memcpy(b.data(),&v,sizeof(v));return Good(std::move(b));
    }
    if(id==560) {
        if(p.size()!=sizeof(C2M_REVERT_GUILD_INVITATION)||!Read(p,3,4)||(p[2]!=GUILD_REVERT_REFUSE&&p[2]!=GUILD_REVERT_AGREE))return Bad();
        return Remap(p,c2m_revert_guild_invitation);
    }
    if(id==565) {
        if(p.size()!=sizeof(C2M_GUILD_CHANGE_POSITION)||!Read(p,2,4)||p[6]<=GUILD_POSITION_LEADER||p[6]>=GUILD_POSITION_TOTAL)return Bad();
        return Remap(p,c2m_guild_change_position);
    }
    if(id==566) {if(p.size()!=sizeof(C2M_GUILD_BANISH_ROLE))return Bad();return Remap(p,c2m_guild_banish_role);}
    if(id==177||id==561) {
        if(p.size()!=2)return Bad();
        return Remap(p,id==177?c2m_guild_role_leave:c2m_disband_guild);
    }
    if(id==176) {
        // WS flex header, mode@4, total@5, reserved@9, count16@13,
        // followed by exactly count role IDs. Reference's scalar last field
        // is only a placeholder for this variable array.
        if(p.size()<19||Read(p,2,2)!=p.size()||p[4]>1)return Bad();
        const unsigned count=Read(p,13,2),total=Read(p,5,4);
        if(!count||count>GUILD_MAX_MEMBER_COUNT||p.size()!=15+std::size_t(count)*4||!total||total>2000000000u||total%count)return Bad();
        // Dedicated subcommand within the existing native511 WS envelope.
        Bytes b(p.size()+2,0);Put(b,0,511,2);Put(b,2,unsigned(b.size()),2);Put(b,4,176,2);
        std::copy(p.begin()+4,p.end(),b.begin()+6);return Good(std::move(b));
    }
    if(id==163) {
        if(p.size()!=sizeof(C2G_GUILD_CONTRIBUTE_FUND))return Bad();
        // Business rejects zero/insufficient funds and reports the real error.
        if(Read(p,2,4)>0x7fffffff)return Bad();
        return Remap(p,c2g_guild_contribute_fund);
    }
    if(id==172) {
        if(p.size()!=sizeof(C2G_GUILD_ENTER_MAP)||(p[2]!=GUILD_ENTER_OWNER&&p[2]!=GUILD_ENTER_ALLIANCE))return Bad();
        return Remap(p,c2g_guild_enter_map);
    }
    if(id==552) {
        if(p.size()!=sizeof(C2M_QUERY_GUILD_NAME)||!Read(p,2,4))return Bad();
        return Remap(p,c2m_query_guild_name);
    }
    if(id==553) {
        if(p.size()!=sizeof(C2M_VIEW_GUILD_LIST)||(p[2]&~GUILD_VIEW_INCLUDE_TOTAL)>GUILD_VIEW_DOWN)return Bad();
        return Remap(p,c2m_view_guild_list);
    }
    if(id==554||id==557) {
        if(p.size()!=2)return Bad();
        return Remap(p,id==554?c2m_more_guild_info:c2m_get_apply_guild_list);
    }
    if(id==555||id==556) {
        if(p.size()!=31)return Bad();
        C2M_FIND_GUILD q{};q.wMsg=id==555?c2m_find_guild:c2m_apply_to_join_guild;q.dwGuildID=Read(p,2,4);
        static_assert(sizeof(C2M_FIND_GUILD)==sizeof(C2M_APPLY_TO_JOIN_GUILD));
        if(!social_codec::Name(p.subspan(6,25),q.szGuildName,sizeof(q.szGuildName),q.dwGuildID!=0))return Bad();
        Bytes b(sizeof(q));std::memcpy(b.data(),&q,sizeof(q));return Good(std::move(b));
    }
    if(id==558) {
        if(p.size()!=sizeof(C2M_REVERT_GUILD_APPLY)||!Read(p,3,4)||(p[2]!=GUILD_REVERT_REFUSE&&p[2]!=GUILD_REVERT_AGREE))return Bad();
        return Remap(p,c2m_revert_guild_apply);
    }
    return No();
}

// Shipped WS uses a 229-byte summary, including eight reserved bytes after
// its 17 building slots. Native summary and its padding must not be memcpy'd.
inline void Summary(Bytes& b,std::size_t at,const ExternalMessage::GUILD_VIEW_SUMMARY& v) {
    auto text=[&](std::size_t off,const char* src,std::size_t cap) {
        std::copy(src,std::find(src,src+cap,0),b.begin()+at+off);
    };
    Put(b,at,v.dwGuildID,4);text(4,v.szGuildName,sizeof(v.szGuildName));
    b[at+29]=v.byGuildLevel;b[at+30]=v.byCurrentMemberCount;
    // Native list producer historically left protection time uninitialized;
    // current producer clears the packet and supplies the actual value.
    Put(b,at+31,v.dwProtectionTime,4);
    text(35,v.szLeaderName,sizeof(v.szLeaderName));text(67,v.szCreaterName,sizeof(v.szCreaterName));
    Put(b,at+99,v.dwCreateTime,4);text(103,v.szAnnounce,sizeof(v.szAnnounce));
    std::copy_n(v.arrBuildingLevel,(std::min)(std::size_t(17),sizeof(v.arrBuildingLevel)),b.begin()+at+204);
}

inline Result Encode(std::span<const std::uint8_t> p,const InventorySettings& cfg={}) {
    using namespace ExternalMessage;
    if(p.size()<2)return Bad();const auto id=Read(p,0,2);
    if(id==850) {
        if(p.size()<6||Read(p,2,2)!=p.size())return Bad();const auto ws=Read(p,4,2);
        if(ws!=639&&ws!=641&&ws!=642)return No();
        if((ws==641&&p.size()!=14)||(ws==642&&p.size()!=262)||(ws==639&&(p.size()<8||p.size()!=8+std::size_t(Read(p,6,2))*13)))return Bad();
        Bytes b((ws==639?4:2)+p.size()-6,0);Put(b,0,ws,2);if(ws==639)Put(b,2,unsigned(b.size()),2);std::copy(p.begin()+6,p.end(),b.begin()+(ws==639?4:2));return Good(std::move(b));
    }
    auto item=[&](std::span<const std::uint8_t> raw){std::size_t used=0;if(!cfg.encodeItemRecord)return Bad();auto r=cfg.encodeItemRecord(raw,used);if(r.status!=Status::Ok||!used||used>raw.size()||r.bytes.size()>192)return Bad();return r;};
    if(id==m2c_guild_view_storage_ack) {
        if(p.size()<7||Read(p,2,2)!=p.size())return Bad();const auto count=Read(p,5,2);
        if(p[4]>=GUILD_STORAGE_MAX_TAG_NUM||count>GUILD_STORAGE_MAX_ITEM_NUM_PER_TAG||p.size()!=7+count*sizeof(GUILD_STORAGE_ITEM_INFO))return Bad();
        Bytes b(8+count*194,0);Put(b,0,613,2);Put(b,2,unsigned(b.size()),2);b[4]=p[4];Put(b,5,count,2);
        for(unsigned i=0;i<count;++i){const auto at=7+i*sizeof(GUILD_STORAGE_ITEM_INFO);if(p[at]!=p[4]||p[at+1]>=GUILD_STORAGE_MAX_ITEM_NUM_PER_TAG)return Bad();auto r=item(p.subspan(at+2,GUILD_MAX_ITEM_BUFFER_LENGTH));if(r.status!=Status::Ok)return r;b[8+i*194]=p[at+1];std::copy(r.bytes.begin(),r.bytes.end(),b.begin()+9+i*194);}return Good(std::move(b));
    }
    if(id==m2c_guild_push_item_ack) {
        if(p.size()<8||Read(p,2,2)!=p.size()||Read(p,6,2)!=p.size()-8||p[4]>=GUILD_STORAGE_MAX_TAG_NUM||p[5]>=GUILD_STORAGE_MAX_ITEM_NUM_PER_TAG)return Bad();
        auto r=item(p.subspan(8));if(r.status!=Status::Ok)return r;Bytes b(8+r.bytes.size(),0);Put(b,0,615,2);Put(b,2,unsigned(b.size()),2);b[4]=p[4];b[5]=p[5];Put(b,6,unsigned(r.bytes.size()),2);std::copy(r.bytes.begin(),r.bytes.end(),b.begin()+8);return Good(std::move(b));
    }
    if(id==m2c_guild_pop_item_ack) {if(p.size()!=sizeof(M2C_GUILD_POP_ITEM_ACK))return Bad();return Remap(p,616);}
    if(id==m2c_guild_move_item_ack) {if(p.size()!=sizeof(M2C_GUILD_MOVE_ITEM_ACK))return Bad();return Remap(p,617);}
    if(id==m2c_guild_storage_event||id==m2c_guild_add_storage_event_ntf) {
        const bool list=id==m2c_guild_storage_event;
        if(list&&(p.size()<5||Read(p,2,2)!=p.size()))return Bad();const unsigned count=list?p[4]:1;
        if(p.size()!=(list?5:2)+std::size_t(count)*sizeof(MSG_GUILD_STORAGE_EVENT))return Bad();
        Bytes b((list?5:2)+std::size_t(count)*201,0);Put(b,0,list?614:619,2);if(list){Put(b,2,unsigned(b.size()),2);b[4]=count;}
        for(unsigned i=0;i<count;++i){const std::size_t src=(list?5:2)+i*sizeof(MSG_GUILD_STORAGE_EVENT),dst=(list?5:2)+i*201;std::copy_n(p.begin()+src,9,b.begin()+dst);auto r=item(p.subspan(src+9,GUILD_MAX_ITEM_BUFFER_LENGTH));if(r.status!=Status::Ok)return r;std::copy(r.bytes.begin(),r.bytes.end(),b.begin()+dst+9);}return Good(std::move(b));
    }
    if(id==m2c_guild_notice_change) {if(p.size()<5||Read(p,2,2)!=p.size()||p.size()>4+GUILD_NOTICE_LEN||p.back()!=0)return Bad();return Remap(p,598);}
    if(id==m2c_guild_forbid_chat_ntf) {if(p.size()!=sizeof(M2C_GUILD_FORBID_CHAT_NTF))return Bad();return Remap(p,599);}
    if(id==m2c_guild_demise_ntf) {if(p.size()!=sizeof(M2C_GUILD_DEMISE_NTF))return Bad();return Remap(p,603);}
    if(id==m2c_guild_apply_alliance_ack||id==m2c_guild_reply_union_app_ack) {if(p.size()!=6)return Bad();return Remap(p,id==m2c_guild_apply_alliance_ack?606:608);}
    if(id==m2c_guild_add_diplomat_ntf) {if(p.size()!=sizeof(M2C_GUILD_ADD_DIPLOMAT_NTF))return Bad();return Remap(p,609);}
    if(id==m2c_guild_change_storage_right_ntf) {if(p.size()!=sizeof(M2C_GUILD_CHANGE_STORAGE_RIGHT_NTF))return Bad();return Remap(p,612);}
    if(id==m2c_guild_get_apply_union_list_ack) {
        if(p.size()<5||Read(p,2,2)!=p.size())return Bad();const auto count=p[4];
        if(p.size()!=sizeof(M2C_GUILD_GET_APPLY_UNION_LIST_ACK)+count*sizeof(APPLY_ALLIANCE_INFO))return Bad();
        Bytes b(5+std::size_t(count)*67,0);Put(b,0,607,2);Put(b,2,unsigned(b.size()),2);b[4]=count;
        for(unsigned i=0;i<count;++i){APPLY_ALLIANCE_INFO v{};std::memcpy(&v,p.data()+5+i*sizeof(v),sizeof(v));auto at=5+i*67;Put(b,at,v.dwGuildID,4);std::copy_n(v.szGuildName,25,b.begin()+at+4);b[at+29]=v.byLevel;b[at+30]=v.byMemberCount;std::copy_n(v.szLeaderName,25,b.begin()+at+31);Put(b,at+63,v.dwWashoutTime,4);}return Good(std::move(b));
    }
    if(id==m2c_guild_add_history_event_ntf) {if(p.size()!=sizeof(M2C_GUILD_ADD_HISTORY_EVENT_NTF))return Bad();return Remap(p,618);}
    if(id==m2c_guild_more_history||id==m2c_guild_more_chest) {
        if(p.size()<6||Read(p,2,2)!=p.size()||p.size()!=6+std::size_t(Read(p,4,2))*sizeof(GUILD_EVENT_INFO))return Bad();return Remap(p,id==m2c_guild_more_history?621:622);
    }
    if(id==m2c_guild_member_salary_change) {if(p.size()!=sizeof(M2C_GUILD_MEMBER_SALARY_CHANGE))return Bad();return Remap(p,620);}
    if(id==m2c_guild_join_guild_ntf) {if(p.size()!=sizeof(M2C_GUILD_JOIN_GUILD_NTF))return Bad();return Remap(p,623);}
    if(id==m2c_guild_upgrade_welfare_ntf) {if(p.size()!=sizeof(M2C_GUILD_UPGRADE_WELFARE_NTF))return Bad();return Remap(p,624);}
    if(id==m2c_guild_update_welfare_ntf) {if(p.size()!=sizeof(M2C_GUILD_UPDATE_WELFARE_NTF))return Bad();return Remap(p,625);}
    if(id==m2c_guild_cancel_welfare_upgrade_ntf) {if(p.size()!=sizeof(M2C_GUILD_CANCEL_WELFARE_UPGRADE_NTF))return Bad();return Remap(p,626);}
    if(id==m2c_guild_upgrade_building_ntf) {if(p.size()!=sizeof(M2C_GUILD_UPGRADE_BUILDING_NTF))return Bad();return Remap(p,627);}
    if(id==m2c_guild_update_building_ntf) {if(p.size()!=sizeof(M2C_GUILD_UPDATE_BUILDING_NTF))return Bad();return Remap(p,628);}
    if(id==m2c_guild_cancel_building_upgrade_ntf) {if(p.size()!=sizeof(M2C_GUILD_CANCEL_BUILDING_UPGRADE_NTF))return Bad();return Remap(p,629);}
    if(id==m2c_guild_battle_achievement) {if(p.size()<5||Read(p,2,2)!=p.size()||p.size()!=5+std::size_t(p[4])*sizeof(GUILD_BATTLE_ACHIEVEMENT_DATA))return Bad();return Remap(p,634);}
    if(id==m2c_guild_sync_war_cd_ntf) {if(p.size()!=sizeof(M2C_GUILD_SYNC_WAR_CD_NTF))return Bad();return Remap(p,636);}
    if(id==m2c_guild_achievement_ack) {if(p.size()!=sizeof(M2C_GUILD_ACHIEVEMENT_ACK))return Bad();return Remap(p,637);}
    if(id==m2c_guild_join_war_ntf) {if(p.size()!=sizeof(M2C_GUILD_JOIN_WAR_NTF))return Bad();return Remap(p,638);}
    if(id==m2c_guild_war_record) {if(p.size()<6||Read(p,2,2)!=p.size()||p.size()!=6+std::size_t(Read(p,4,2))*sizeof(GUILD_WAR_RECORD_INFO))return Bad();return Remap(p,639);}
    if(id==m2c_be_invited_to_join_guild) {
        if(p.size()!=sizeof(M2C_BE_INVITED_TO_JOIN_GUILD))return Bad();M2C_BE_INVITED_TO_JOIN_GUILD v{};std::memcpy(&v,p.data(),sizeof(v));
        Bytes b(63,0);Put(b,0,595,2);Put(b,2,v.dwRoleID,4);
        std::copy(v.szRoleName,std::find(v.szRoleName,v.szRoleName+sizeof(v.szRoleName),0),b.begin()+6);
        std::copy(v.szGuildName,std::find(v.szGuildName,v.szGuildName+sizeof(v.szGuildName),0),b.begin()+38);return Good(std::move(b));
    }
    if(id==m2c_invite_to_join_guild_ack) {
        if(p.size()!=sizeof(M2C_INVITE_TO_JOIN_GUILD_ACK))return Bad();M2C_INVITE_TO_JOIN_GUILD_ACK v{};std::memcpy(&v,p.data(),sizeof(v));
        // Native refusal is 0; shipped WS displays refusal as 2 (agreement is 1).
        if(v.byReplyType!=GUILD_REPLY_AGREE&&v.byReplyType!=GUILD_REPLY_REFUSE)return Bad();
        Bytes b(35,0);Put(b,0,596,2);b[2]=v.byReplyType==GUILD_REPLY_AGREE?1:2;
        std::copy(v.szRoleName,std::find(v.szRoleName,v.szRoleName+sizeof(v.szRoleName),0),b.begin()+3);return Good(std::move(b));
    }
    if(id==m2c_guild_change_position_ntf) {if(p.size()!=sizeof(M2C_GUILD_CHANGE_POSITION_NTF))return Bad();return Remap(p,600);}
    if(id==m2c_guild_role_leave_ntf) {if(p.size()!=sizeof(M2C_GUILD_ROLE_LEAVE_NTF))return Bad();return Remap(p,601);}
    if(id==m2c_disband_guild_ntf) {if(p.size()!=sizeof(M2C_DISBAND_GUILD_NTF))return Bad();return Remap(p,597);}
    if(id==m2c_guild_role_leave_ack) {if(p.size()!=sizeof(M2C_GUILD_ROLE_LEAVE_ACK))return Bad();return Remap(p,602);}
    if(id==m2c_guild_del_diplomat_ntf) {if(p.size()!=sizeof(M2C_GUILD_DEL_DIPLOMAT_NTF))return Bad();return Remap(p,610);}
    // Shipping profile 084cece9. The head-name badge depends on the
    // global current holder, not just the guild name cache (583).
    // Native guild storage errors precede the WS entries by two.
    if(id==m2c_error_notify && p.size()==sizeof(M2C_ERROR_NOTIFY)){
        const auto reason=Read(p,2,4);
        if(reason>=errGuildStorageTargetSlotError && reason<=errGuildStorageSlotUsing){
            Bytes b(p.begin(),p.end());
            Put(b,2,6737u+(reason-errGuildStorageTargetSlotError),4);
            return Good(std::move(b));
        }
    }
    if(id==m2c_erect_statue) {
        // Single persistent lord in this realm. Only pedestal 8611 exists in Mir_Pb02.
        // The current client selects 8616,8611,8614,8615 respectively in the four rows.
        static_assert(sizeof(M2C_ERECT_STATUE)==51 && ROLE_NAME_LEN==25 && NES_VISIBLE_TOTAL==3);
        if(p.size()!=51 || !Read(p,2,4) || Read(p,2,4)>=0x10000000u ||
           p[31]>=7 || p[32]<1 || p[32]>2)return Bad();
        const auto last=std::find(p.begin()+6,p.begin()+31,0);
        if(last==p.begin()+6||last==p.begin()+31)return Bad();
        Bytes b(226,0);
        Put(b,0,665,2);
        constexpr unsigned row=2+56;
        Put(b,row,Read(p,2,4),4);
        std::copy(p.begin()+6,last,b.begin()+row+4);
        std::copy_n(p.begin()+31,20,b.begin()+row+36);
        return Good(std::move(b));
    }
    if(id==m2c_occupy_sabac) {
        static_assert(sizeof(M2C_OCCUPY_SABAC)==10);
        if(p.size()!=10)return Bad();
        return Remap(p,663);
    }
    if(id==g2c_occupy_sabac) {
        if(p.size()!=10)return Bad();
        return Remap(p,285);
    }
    if(id==g2c_sabac_state_change) {
        static_assert(sizeof(G2C_SABAC_STATE_CHANGE)==3);
        if(p.size()!=3||p[2]>1)return Bad();
        return Remap(p,284);
    }
    if(id==m2c_enroll_sabac) {
        if(p.size()!=6)return Bad();
        return Remap(p,664);
    }
    if(id==m2c_sabac_winner_login) {
        if(p.size()!=sizeof(M2C_SABAC_WINNER_LOGIN))return Bad();
        Bytes b(34,0);Put(b,0,666,2);
        const auto last=std::find(p.begin()+2,p.end(),0);
        if(last-p.begin()>33)return Bad();
        std::copy(p.begin()+2,last,b.begin()+2);
        return Good(std::move(b));
    }
    if(id==m2c_query_guild_name_ack) {
        if(p.size()!=sizeof(M2C_QUERY_GUILD_NAME_ACK))return Bad();
        M2C_QUERY_GUILD_NAME_ACK v{};std::memcpy(&v,p.data(),sizeof(v));
        if(!v.dwGuildID)return Bad();
        Bytes b(48,0);Put(b,0,583,2);Put(b,2,v.dwGuildID,4);
        std::copy(v.szGuildName,std::find(v.szGuildName,v.szGuildName+sizeof(v.szGuildName),0),b.begin()+6);
        Put(b,31,v.dwLeaderID,4);Put(b,35,v.dwCreateTime,4);b[39]=v.byMemberCount;b[40]=v.byMainLevel;b[41]=v.byHouseLevel;
        Put(b,42,v.bySabacState,4);b[46]=1;return Good(std::move(b));
    }
    if(id==m2c_view_guild_list_ack) {
        if(p.size()<sizeof(M2C_VIEW_GUILD_LIST_ACK)||Read(p,2,2)!=p.size())return Bad();
        M2C_VIEW_GUILD_LIST_ACK v{};std::memcpy(&v,p.data(),sizeof(v));
        const bool includeTotal=(v.byViewType&GUILD_VIEW_INCLUDE_TOTAL)!=0;
        const auto viewType=v.byViewType&~GUILD_VIEW_INCLUDE_TOTAL;
        const auto rowsEnd=sizeof(v)+v.byCount*sizeof(GUILD_VIEW_SUMMARY);
        if(viewType>GUILD_VIEW_DOWN||v.byCount>MAX_VIEW_GUILD_LIST_COUNT||p.size()!=rowsEnd+(includeTotal?4:0))return Bad();
        const unsigned prefix=includeTotal?10:6;
        Bytes b(prefix+std::size_t(v.byCount)*229,0);Put(b,0,585,2);Put(b,2,unsigned(b.size()),2);
        if(includeTotal){const auto total=Read(p,rowsEnd,4);if(total<v.byCount)return Bad();Put(b,4,total,4);}
        b[prefix-2]=static_cast<std::uint8_t>(viewType);b[prefix-1]=v.byCount;
        for(unsigned i=0;i<v.byCount;++i){GUILD_VIEW_SUMMARY row{};std::memcpy(&row,p.data()+sizeof(v)+i*sizeof(row),sizeof(row));Summary(b,prefix+i*229,row);}
        return Good(std::move(b));
    }
    if(id==m2c_find_guild_ack) {
        if(p.size()!=sizeof(M2C_FIND_GUILD_ACK))return Bad();M2C_FIND_GUILD_ACK v{};std::memcpy(&v,p.data(),sizeof(v));
        Bytes b(231,0);Put(b,0,587,2);Summary(b,2,v.data);return Good(std::move(b));
    }
    if(id==m2c_more_guild_info_ack) {if(p.size()!=sizeof(M2C_MORE_GUILD_INFO_ACK))return Bad();return Remap(p,586);}
    if(id==m2c_apply_to_join_guild_ack||id==m2c_revert_guild_apply_ack||id==m2c_guild_del_member_ntf) {
        if(p.size()!=6)return Bad();return Remap(p,id==m2c_apply_to_join_guild_ack?589:id==m2c_revert_guild_apply_ack?591:594);
    }
    if(id==m2c_get_apply_guild_list_ack) {
        if(p.size()<sizeof(M2C_GET_APPLY_GUILD_LIST_ACK)||Read(p,2,2)!=p.size())return Bad();
        const unsigned count=Read(p,4,2);
        if(p.size()!=sizeof(M2C_GET_APPLY_GUILD_LIST_ACK)+std::size_t(count)*sizeof(GUILD_APPLICANT_INFO))return Bad();
        Bytes b(6+std::size_t(count)*42,0);Put(b,0,590,2);Put(b,2,unsigned(b.size()),2);Put(b,4,count,2);
        for(unsigned i=0;i<count;++i) {
            GUILD_APPLICANT_INFO v{};std::memcpy(&v,p.data()+6+i*sizeof(v),sizeof(v));const auto at=6+i*42;
            Put(b,at,v.dwRoleID,4);std::copy(v.szRoleName,std::find(v.szRoleName,v.szRoleName+sizeof(v.szRoleName),0),b.begin()+at+4);
            b[at+36]=v.byLevel;b[at+37]=v.byClass;Put(b,at+38,v.dwEndTime,4);
        }
        return Good(std::move(b));
    }
    if(id==m2c_guild_add_member_ntf) {
        if(p.size()!=sizeof(M2C_GUILD_ADD_MEMBER_NTF))return Bad();
        M2C_GUILD_ADD_MEMBER_NTF v{};std::memcpy(&v,p.data(),sizeof(v));const auto& m=v.info;
        Bytes b(54,0);Put(b,0,593,2);Put(b,2,m.dwRoleID,4);
        std::copy(m.szRoleName,std::find(m.szRoleName,m.szRoleName+sizeof(m.szRoleName),0),b.begin()+6);
        b[38]=m.byPosition;b[39]=m.byLevel;b[40]=m.byClass;
        Put(b,41,unsigned(m.nSceneID),4);Put(b,45,unsigned(m.nLastLoginTime),4);
        b[53]=(m.byFlag&GUILD_FLAG_IS_CHAT_FORBIDDEN)!=0;return Good(std::move(b));
    }
    if(id==g2c_guild_contribute_ack) {if(p.size()!=sizeof(G2C_GUILD_CONTRIBUTE_ACK))return Bad();return Remap(p,226);}
    if(id==m2c_guild_contribute_ack) {if(p.size()!=sizeof(M2C_GUILD_CONTRIBUTE_ACK))return Bad();return Remap(p,604);}
    if(id==m2c_guild_attr_modify_ntf) {if(p.size()!=sizeof(M2C_GUILD_ATTR_MODIFY_NTF))return Bad();return Remap(p,605);}
    if(id==m2c_guild_notify_ntf) {if(p.size()!=sizeof(M2C_GUILD_NOTIFY_NTF))return Bad();return Remap(p,611);}
    return No();
}
}
