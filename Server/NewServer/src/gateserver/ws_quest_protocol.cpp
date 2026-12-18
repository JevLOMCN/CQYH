#include <Windows.h>
#include "std_type.h"
#include "c2g_message.h"
#include "g2c_message.h"
#include "role_db_def.h"
#include "quest_def.h"
#include "variable_def.h"
#include "ws_first_wing_quest.h"
#include "ws_quest_protocol.h"
#include <algorithm>
#include <cstddef>
#include <cstring>
namespace cqyh::ws {
namespace {
using Bytes=std::vector<std::uint8_t>;
static_assert(QuestRoleLimit==MAX_ROLE_VARIABLE_COUNT);
QuestRoleIndices roleProgress;
std::uint32_t Get(std::span<const std::uint8_t> p,std::size_t o,unsigned n){std::uint32_t v=0;for(unsigned i=0;i<n;++i)v|=static_cast<std::uint32_t>(p[o+i])<<(8*i);return v;}
void Put(Bytes& b,std::size_t o,std::uint32_t v,unsigned n){for(unsigned i=0;i<n;++i)b[o+i]=static_cast<std::uint8_t>(v>>(8*i));}
Result Bad(){return {Status::Malformed,{}};}
Result No(){return {Status::Unsupported,{}};}
bool QuestId(std::uint32_t id){return id>0&&id<=0x7fffffff;}
}
void SetQuestRoleProgressCatalog(const QuestRoleIndices& progress, bool snowReputation) {
    roleProgress=progress;
    // The old UI still tests its variable, but the server checks faction 23 directly.
    if(snowReputation)roleProgress.set(865);
}

Result DecodeQuestInbound(std::span<const std::uint8_t> p){
    if(p.size()<2)return Bad();const auto id=Get(p,0,2);
    if(id==123){
        static_assert(sizeof(ExternalMessage::C2G_EXPLORE_ZONE)==2);
        if(p.size()!=2)return Bad();
        Bytes b(2,0);Put(b,0,ExternalMessage::c2g_explore_zone,2);
        return {Status::Ok,std::move(b)};
    }
    if(id==236){
        // WS sends only questID. -1 selects the item-backed WS quest route;
        // ordinary native fly-zone indices retain their original behavior.
        if(p.size()!=6||!QuestId(Get(p,2,4)))return Bad();
        Bytes b(sizeof(ExternalMessage::C2G_FLY_TO_QUEST_ZONE),0);
        Put(b,0,ExternalMessage::c2g_fly_to_quest_zone,2);
        Put(b,2,Get(p,2,4),4);Put(b,6,0xffffffffu,4);
        return {Status::Ok,std::move(b)};
    }
    if(id==113){
        if(p.size()!=sizeof(ExternalMessage::C2G_ACCEPT_QUEST))return Bad();
        const auto quest=Get(p,2,4),type=Get(p,6,4);
        // Reference ProcessActionNPC(actionValue,actionType), despite misleading
        // packet field names, is questID/type/source, just like the native GS.
        if((quest==0&&type!=qatEmegency)||(quest!=0&&(!QuestId(quest)||(type!=qatNpc&&type!=qatShare))))return No();
        Bytes b(p.begin(),p.end());Put(b,0,ExternalMessage::c2g_accept_quest,2);return {Status::Ok,std::move(b)};
    }
    if(id==114||id==115){
        const auto size=id==114?sizeof(ExternalMessage::C2G_COMPLETE_QUEST):sizeof(ExternalMessage::C2G_ABANDON_QUEST);
        if(p.size()!=size)return Bad();if(!QuestId(Get(p,2,4)))return Bad();
        // -1 means there is no class/sex-compatible selectable reward. The
        // actual client sends this sentinel for quests without a selection;
        // native Complete validates a nonnegative slot only when required.
        if(id==114){const auto award=Get(p,6,4);if(award!=0xffffffffu&&award>=MAX_SELECTABLE_REWARD_COUNT)return No();}
        Bytes b(p.begin(),p.end());Put(b,0,id==114?ExternalMessage::c2g_complete_quest:ExternalMessage::c2g_abandon_quest,2);
        return {Status::Ok,std::move(b)};
    }
    return No();
}
Result EncodeQuestOutbound(std::span<const std::uint8_t> p){
    if(p.size()<2)return Bad();const auto id=Get(p,0,2);
    if(id==ExternalMessage::g2c_sync_quest_list){
        using Native=ROLE_DB_QUEST_DATA;using Accepted=Native::ROLE_DB_ACCEPTED_QUEST;
        constexpr std::size_t header=sizeof(ExternalMessage::G2C_SYNC_QUEST_LIST),wsPrefix=1577;
        static_assert(sizeof(Native)==1091&&sizeof(Accepted)==64);
        static_assert(offsetof(Native,byRepeatQuest)==256&&offsetof(Native,dwRepeatQuestScanTime)==512&&offsetof(Native,stCircleQuestData)==530);
        if(p.size()<header+sizeof(Native)||p.size()>65535||Get(p,2,2)!=p.size())return Bad();
        const auto data=p.subspan(header);const auto count=data[offsetof(Native,byAcceptedQuestCount)];
        if(count>MAX_ACCEPTED_NORMAL_QUEST_COUNT+MAX_ACCEPTED_EMERGENCY_QUEST_COUNT)return Bad();
        const auto nativeSize=sizeof(Native)+count*sizeof(Accepted);
        if(data.size()<nativeSize)return Bad();
        std::array<std::uint8_t,512> milestones{};
        std::array<bool,512> received{};
        const auto footer=data.subspan(nativeSize);
        if(footer.size()%cqyh::quests::FirstWingFooterSize ||
           footer.size()>cqyh::quests::ExtendedMilestones.size()*cqyh::quests::FirstWingFooterSize)return Bad();
        for(std::size_t off=0;off<footer.size();off+=cqyh::quests::FirstWingFooterSize) {
            unsigned quest=0,completed=0;
            if(!cqyh::quests::ReadMilestoneFooter(footer.data()+off,cqyh::quests::FirstWingFooterSize,quest,completed))return Bad();
            const auto index=quest-cqyh::quests::ExtendedRepeatBase;
            if(index<256 || index>=milestones.size() || received[index])return Bad();
            received[index]=true;
            milestones[index]=static_cast<std::uint8_t>(completed);
        }
        Bytes b(header+wsPrefix+count*sizeof(Accepted),0);Put(b,0,20,2);Put(b,2,static_cast<std::uint32_t>(b.size()),2);
        std::copy_n(data.begin(),256,b.begin()+header); // 2048 normal completion bits.
        std::copy_n(data.begin()+256,256,b.begin()+header+256); // Existing 256 repeat counters; WS capacity512.
        std::copy(milestones.begin()+256,milestones.end(),b.begin()+header+512);
        std::copy_n(data.begin()+512,5,b.begin()+header+768); // Scan/count.
        // Native Save does not initialize nVatality. Shipping does not consume
        // it here; do not leak four bytes of allocator memory into the wire.
        std::copy_n(data.begin()+521,9,b.begin()+header+777); // Record/emergency fields.
        std::copy_n(data.begin()+530,sizeof(Native::stCircleQuestData),b.begin()+header+786);
        // Shipping CFFF30 does not consume the expanded bounty/reward region
        // [1299,1577). Bounty business has separate WS messages; never interpret
        // native daily-quest bytes as its incompatible newer structure.
        for(unsigned i=0;i<count;++i){
            const auto source=sizeof(Native)+i*sizeof(Accepted);
            if(!QuestId(Get(data,source,4)))return Bad();
            std::copy_n(data.begin()+source,sizeof(Accepted),b.begin()+header+wsPrefix+i*sizeof(Accepted));
        }
        return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_update_variable){
        if(p.size()!=sizeof(ExternalMessage::G2C_UPDATE_VARIABLE))return Bad();
        // Both producer and actual Shipping187 switch prove only these quest
        // namespaces. Role/menu variables remain deliberately unsupported.
        const auto index=Get(p,3,2);
        // Dedicated server projection, not the unrelated legacy role variable50.
        // The owner persists the full client50 bitfield and ORs only bit0x20
        // after normal completion of quest2022; preserve every other bit.
        if(p[2]==vtRole && index==2030) {
            if(!QuestId(Get(p,5,4)))return Bad();
            Bytes b(p.begin(),p.end());Put(b,0,187,2);Put(b,3,50,2);
            return {Status::Ok,std::move(b)};
        }
        if(p[2]==vtRole && index<roleProgress.size() && roleProgress.test(index)) {
            if(!QuestId(Get(p,5,4)))return Bad();
            Bytes b(p.begin(),p.end());Put(b,0,187,2);
            if(index==664 || index==1247)Put(b,9,Get(p,9,4)>0?1u:0u,4);
            return {Status::Ok,std::move(b)};
        }
        if(p[2]!=vtQuest&&p[2]!=vtKillNpcCount)return No();
        if(Get(p,3,2)>=MAX_CONDITION_PER_QUEST||!QuestId(Get(p,5,4)))return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,187,2);return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_accept_quest||id==ExternalMessage::g2c_abandon_quest||id==ExternalMessage::g2c_complete_quest){
        if(p.size()!=6||!QuestId(Get(p,2,4)))return Bad();
        const auto ws=id==ExternalMessage::g2c_accept_quest?164u:id==ExternalMessage::g2c_abandon_quest?165u:166u;
        Bytes b(ws==165?10:6,0);Put(b,0,ws,2);std::copy_n(p.begin()+2,4,b.begin()+2);
        // Native abandon is sent only after real successful CanAbandon/Abandon;
        // WS result0 is the reference success value, not a synthetic GS ACK.
        return {Status::Ok,std::move(b)};
    }
    return No();
}
}
