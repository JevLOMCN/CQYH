#include <Windows.h>
#include "std_type.h"
#include "c2g_message.h"
#include "g2c_message.h"
#include "role_db_def.h"
#include "quest_def.h"
#include "variable_def.h"
#include "ws_quest_protocol.h"
#include "ws_first_wing_quest.h"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace cqyh::ws;using B=std::vector<std::uint8_t>;
void put(B& b,std::size_t o,std::uint32_t v,unsigned n){for(unsigned i=0;i<n;++i)b[o+i]=static_cast<std::uint8_t>(v>>(8*i));}
std::uint32_t get(const B& b,std::size_t o,unsigned n){std::uint32_t v=0;for(unsigned i=0;i<n;++i)v|=static_cast<std::uint32_t>(b[o+i])<<(8*i);return v;}
B state(unsigned count){B b(4+sizeof(ROLE_DB_QUEST_DATA)+64*count);put(b,0,ExternalMessage::g2c_sync_quest_list,2);put(b,2,static_cast<std::uint32_t>(b.size()),2);b[4+516]=static_cast<std::uint8_t>(count);return b;}
int main(){unsigned checks=0;auto check=[&](bool b){assert(b);++checks;};
    auto p=state(0);p[4+1]=0x80;p[4+256+25]=7;put(p,4+512,0x12345678,4);p[4+529]=3;put(p,4+517,0xcccccccc,4);
    put(p,4+531,100,4);put(p,4+531+128,9,4);put(p,4+531+256,2,4);
    auto r=EncodeQuestOutbound(p);check(r.status==Status::Ok&&r.bytes.size()==1581);check(get(r.bytes,0,2)==20&&get(r.bytes,2,2)==1581);
    check(r.bytes[5]==0x80&&r.bytes[4+281]==7&&get(r.bytes,4+768,4)==0x12345678&&r.bytes[4+785]==3);
    check(get(r.bytes,4+787,4)==100&&get(r.bytes,4+787+128,4)==9&&get(r.bytes,4+787+256,4)==2);
    check(get(r.bytes,4+773,4)==0);
    for(unsigned i=512;i<768;++i)check(r.bytes[4+i]==0); // No nonexistent repeat completions fabricated.
    p=state(2);for(unsigned i=0;i<2;++i){const auto off=4+sizeof(ROLE_DB_QUEST_DATA)+64*i;put(p,off,100+i,4);put(p,off+4,12345+i,4);for(unsigned n=8;n<64;++n)p[off+n]=static_cast<std::uint8_t>(n+i);}
    r=EncodeQuestOutbound(p);check(r.status==Status::Ok&&r.bytes.size()==1709&&r.bytes[4+772]==2);
    check(B(p.begin()+4+sizeof(ROLE_DB_QUEST_DATA),p.end())==B(r.bytes.begin()+4+1577,r.bytes.end()));
    auto bad=p;bad[2]--;check(EncodeQuestOutbound(bad).status==Status::Malformed);
    bad=p;bad.pop_back();put(bad,2,static_cast<std::uint32_t>(bad.size()),2);check(EncodeQuestOutbound(bad).status==Status::Malformed);
    bad=state(26);check(EncodeQuestOutbound(bad).status==Status::Malformed);
    bad=state(1);check(EncodeQuestOutbound(bad).status==Status::Malformed); // questID zero is not an accepted record.
    for(auto type:{qatNpc,qatShare}){B b(14);put(b,0,113,2);put(b,2,101,4);put(b,6,type,4);put(b,10,31,4);r=DecodeQuestInbound(b);check(r.status==Status::Ok&&get(r.bytes,0,2)==ExternalMessage::c2g_accept_quest&&get(r.bytes,2,4)==101&&get(r.bytes,6,4)==static_cast<unsigned>(type)&&get(r.bytes,10,4)==31);}
    B urgent(14);put(urgent,0,113,2);put(urgent,6,qatEmegency,4);check(DecodeQuestInbound(urgent).status==Status::Ok);
    put(urgent,2,101,4);check(DecodeQuestInbound(urgent).status==Status::Unsupported);
    B fly(6);put(fly,0,236,2);put(fly,2,1445,4);r=DecodeQuestInbound(fly);
    check(r.status==Status::Ok&&r.bytes.size()==10&&get(r.bytes,0,2)==ExternalMessage::c2g_fly_to_quest_zone&&get(r.bytes,2,4)==1445&&get(r.bytes,6,4)==0xffffffffu);
    auto flyBad=fly;flyBad.pop_back();check(DecodeQuestInbound(flyBad).status==Status::Malformed);
    flyBad=fly;flyBad.push_back(0);check(DecodeQuestInbound(flyBad).status==Status::Malformed);
    put(fly,2,0,4);check(DecodeQuestInbound(fly).status==Status::Malformed);
    B complete(10);put(complete,0,114,2);put(complete,2,101,4);r=DecodeQuestInbound(complete);check(r.status==Status::Ok&&get(r.bytes,0,2)==ExternalMessage::c2g_complete_quest);
    put(complete,6,MAX_SELECTABLE_REWARD_COUNT,4);check(DecodeQuestInbound(complete).status==Status::Unsupported);
    put(complete,6,0xffffffffu,4);r=DecodeQuestInbound(complete);check(r.status==Status::Ok&&get(r.bytes,6,4)==0xffffffffu);
    put(complete,6,0xfffffffeu,4);check(DecodeQuestInbound(complete).status==Status::Unsupported);
    put(complete,6,0xffu,4);check(DecodeQuestInbound(complete).status==Status::Unsupported);
    B abandon(6);put(abandon,0,115,2);put(abandon,2,101,4);check(DecodeQuestInbound(abandon).status==Status::Ok);
    for(auto id:{ExternalMessage::g2c_accept_quest,ExternalMessage::g2c_abandon_quest,ExternalMessage::g2c_complete_quest}){B b(6);put(b,0,id,2);put(b,2,101,4);r=EncodeQuestOutbound(b);check(r.status==Status::Ok&&get(r.bytes,2,4)==101);if(id==ExternalMessage::g2c_abandon_quest)check(r.bytes.size()==10&&get(r.bytes,6,4)==0);}
    B variable(13);put(variable,0,ExternalMessage::g2c_update_variable,2);variable[2]=vtRole;
    check(EncodeQuestOutbound(variable).status==Status::Unsupported);
    for(auto type:{vtQuest,vtKillNpcCount})for(unsigned index=0;index<4;++index){variable[2]=static_cast<std::uint8_t>(type);put(variable,3,index,2);put(variable,5,101,4);put(variable,9,17,4);r=EncodeQuestOutbound(variable);check(r.status==Status::Ok&&get(r.bytes,0,2)==187&&get(r.bytes,3,2)==index&&get(r.bytes,5,4)==101&&get(r.bytes,9,4)==17);}
    put(variable,3,4,2);check(EncodeQuestOutbound(variable).status==Status::Malformed);
    for (unsigned done : {0u, 1u}) {
        auto extended=state(1);put(extended,4+sizeof(ROLE_DB_QUEST_DATA),cqyh::quests::FirstWingQuest,4);
        const auto footer=extended.size();extended.resize(footer+cqyh::quests::FirstWingFooterSize);
        cqyh::quests::WriteFirstWingFooter(reinterpret_cast<char*>(extended.data()+footer),done!=0);
        put(extended,2,static_cast<unsigned>(extended.size()),2);
        auto converted=EncodeQuestOutbound(extended);
        check(converted.status==Status::Ok);
        check(converted.bytes[4+256+cqyh::quests::FirstWingClientRepeatIndex]==done);
        check(get(converted.bytes,4+1577,4)==cqyh::quests::FirstWingQuest);
        for(unsigned i=256;i<512;++i)if(i!=cqyh::quests::FirstWingClientRepeatIndex)check(converted.bytes[4+256+i]==0);
        auto corrupt=extended;corrupt[footer]^=1;check(EncodeQuestOutbound(corrupt).status==Status::Malformed);
        corrupt=extended;corrupt[footer+4]^=1;check(EncodeQuestOutbound(corrupt).status==Status::Malformed);
        corrupt=extended;corrupt[footer+8]=2;check(EncodeQuestOutbound(corrupt).status==Status::Malformed);
        for(unsigned cut=1;cut<=cqyh::quests::FirstWingFooterSize;++cut){
            corrupt=extended;corrupt.resize(corrupt.size()-cut);put(corrupt,2,static_cast<unsigned>(corrupt.size()),2);
            check(EncodeQuestOutbound(corrupt).status==(cut==cqyh::quests::FirstWingFooterSize?Status::Ok:Status::Malformed));
        }
    }
    std::cout<<checks<<" quest checks passed; native accept/complete/abandon="<<ExternalMessage::c2g_accept_quest<<'/'<<ExternalMessage::c2g_complete_quest<<'/'<<ExternalMessage::c2g_abandon_quest<<" outbound="<<ExternalMessage::g2c_accept_quest<<'/'<<ExternalMessage::g2c_abandon_quest<<'/'<<ExternalMessage::g2c_complete_quest<<'\n';
}

