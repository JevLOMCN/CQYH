#pragma once
#include "ws_protocol.h"
#include "ws_rank_policy.h"
#include "c2m_message.h"
#include "m2c_message.h"
#include "ws_commerce_message.h"
#include <cstring>
#include <algorithm>
namespace cqyh::ws::rank_codec {
inline Result Decode(std::span<const std::uint8_t> p){
    if(p.size()<2)return {Status::Malformed,{}};
    const auto id=p[0]|unsigned(p[1])<<8;
    if(id==513||id==515){
        if(p.size()!=sizeof(ExternalMessage::C2M_QUERY_ROLE_INFO))return {Status::Malformed,{}};
        ExternalMessage::C2M_QUERY_ROLE_INFO q{};std::memcpy(&q,p.data(),sizeof(q));
        if(!q.dwRoleID)return {Status::Malformed,{}};
        q.wMsg=ExternalMessage::c2m_query_role_info;q.dwCRC=0;
        std::vector<std::uint8_t>b(sizeof(q));std::memcpy(b.data(),&q,sizeof(q));return {Status::Ok,std::move(b)};
    }
    if(id!=604&&id!=cqyh::ranking::CurrentRequest)return {Status::Unsupported,{}};
    if(p.size()!=10)return {Status::Malformed,{}};
    int ws,page;std::memcpy(&ws,p.data()+2,4);std::memcpy(&page,p.data()+6,4);
    const bool current=id==cqyh::ranking::CurrentRequest;
    const int type=current?cqyh::ranking::CurrentNative(ws):cqyh::ranking::Native(ws);
    if((current?!cqyh::ranking::CurrentValid(ws):type<0)||page<0||page>=MAX_RANK_LIST_NODE_COUNT/MAX_RANK_NODE_NUM_PER_PAGE)return {Status::Malformed,{}};
    ExternalMessage::C2M_QUERY_RANKLIST q{};q.wMsg=ExternalMessage::c2m_query_ranklist;
    q.nRanklistID=(current?cqyh::ranking::CurrentMarker:cqyh::ranking::WsMarker)|(ws<<8)|(type<0?255:type);q.nPageSize=page;
    std::vector<std::uint8_t>b(sizeof(q));std::memcpy(b.data(),&q,sizeof(q));return {Status::Ok,std::move(b)};
}
inline Result Encode(std::span<const std::uint8_t> p){
    if(p.size()<2)return {Status::Malformed,{}};
    const auto id=p[0]|unsigned(p[1])<<8;
    if(id==ExternalMessage::ws_commerce_message&&p.size()>=6){
        unsigned target=p[4]|unsigned(p[5])<<8;
        if(target!=cqyh::ranking::CurrentIdentity)return {Status::Unsupported,{}};
        if(p.size()!=74||(p[2]|unsigned(p[3])<<8)!=p.size())return {Status::Malformed,{}};
        std::vector<std::uint8_t>b(70,0);b[0]=target&255;b[1]=target>>8;
        std::copy(p.begin()+6,p.end(),b.begin()+2);return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::m2c_sync_role_info){
        if(p.size()!=sizeof(ExternalMessage::M2C_SYNC_ROLE_INFO))return {Status::Malformed,{}};
        ExternalMessage::M2C_SYNC_ROLE_INFO q{};std::memcpy(&q,p.data(),sizeof(q));
        if(!q.dwRoleID||q.byClass>6||q.bySex<1||q.bySex>2)return {Status::Malformed,{}};
        std::vector<std::uint8_t>b(66,0);b[0]=1;b[1]=2;std::memcpy(b.data()+2,&q.dwRoleID,4);
        std::memcpy(b.data()+6,q.szRoleName,sizeof(q.szRoleName));
        b[38]=q.byClass;b[39]=q.bySex;b[40]=q.byVIPLevel;
        static_assert(sizeof(q.szGuildName)==25);std::memcpy(b.data()+41,q.szGuildName,25);
        return {Status::Ok,std::move(b)};
    }
    if(id!=ExternalMessage::m2c_query_ranklist)return {Status::Unsupported,{}};
    if(p.size()!=sizeof(ExternalMessage::M2C_QUERY_RANKLIST))return {Status::Malformed,{}};
    ExternalMessage::M2C_QUERY_RANKLIST q{};std::memcpy(&q,p.data(),sizeof(q));
    if(!(q.byRankListType&128))return {Status::Unsupported,{}};
    const bool current=(q.nTotalPage&cqyh::ranking::CurrentCountMarker)!=0;
    const int ws=q.byRankListType&127;
    if((current?!cqyh::ranking::CurrentValid(ws):cqyh::ranking::Native(ws)<0)||q.nTotalPage<0)return {Status::Malformed,{}};
    if(current)q.nTotalPage&=~cqyh::ranking::CurrentCountMarker;
    q.wMsg=662;q.byRankListType=static_cast<UINT8>(ws);
    if(current?cqyh::ranking::CurrentIsLevel(ws):cqyh::ranking::IsLevel(ws))for(int i=0;i<MAX_RANK_NODE_NUM_PER_PAGE;++i)
        q.llValue[i]=static_cast<INT64>(static_cast<UINT64>(q.llValue[i]&255)<<56);
    static_assert(sizeof(q)==191);
    std::vector<std::uint8_t>b(sizeof(q));std::memcpy(b.data(),&q,sizeof(q));return {Status::Ok,std::move(b)};
}
}
