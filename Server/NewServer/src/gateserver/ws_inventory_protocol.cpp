#include <Windows.h>
#include "std_type.h"
#include "g2c_message.h"
#include "c2g_message.h"
#include "item_def.h"
#include "error_def.h"
#include "ws_inventory_protocol.h"
#include "ws_equipment_slots.h"
#include <algorithm>
#include <cstring>
namespace cqyh::ws {
namespace {
using Bytes=std::vector<std::uint8_t>;
std::uint16_t Get16(std::span<const std::uint8_t> b,std::size_t o){return static_cast<std::uint16_t>(b[o]|(static_cast<unsigned>(b[o+1])<<8));}
void Put16(Bytes& b,std::size_t o,std::uint16_t v){b[o]=static_cast<std::uint8_t>(v);b[o+1]=static_cast<std::uint8_t>(v>>8);}
Result Bad(){return {Status::Malformed,{}};}
Result No(){return {Status::Unsupported,{}};}
bool Container(std::uint8_t c){return c<CONSLOT_COUNT;}
void ObserveRefinedWeapon(RuneRefinementState& state,std::span<const std::uint8_t> record){
    if(!state.pending||record.size()<38||record[13]!=state.container||record[14]!=state.slot)return;
    state.ready=false;
    const auto mask=Get16(record,24);
    const std::uint32_t bits=record[26]|(std::uint32_t(record[27])<<8)|(std::uint32_t(record[28])<<16)|(std::uint32_t(record[29])<<24);
    std::size_t at=34+(bits&1?1:0);
    for(unsigned i=0;i<4;++i)if(bits&(2u<<i))at+=2;
    const std::uint32_t extra=record[30]|(std::uint32_t(record[31])<<8)|(std::uint32_t(record[32])<<16)|(std::uint32_t(record[33])<<24);
    if(extra&~1u)return;if(extra&1u)at+=2;
    if(!(mask&0x100)||(mask&0xff)>=8)return;
    std::array<std::uint16_t,2> result{};
    for(unsigned group=0;group<8;++group)if(mask&(0x100u<<group)){
        if(at+6>record.size())return;const auto runes=Get16(record,at);at+=6;
        if(runes&~0x3fu)return;
        for(unsigned i=0;i<6;++i)if(runes&(1u<<i)){
            if(at+2>record.size())return;
            if(group==(mask&0xff)&&i<2)result[i]=Get16(record,at);at+=2;
        }
    }
    if(!result[0]&&!result[1])return;
    state.runes=result;state.ready=true;
}
}
Result DecodeInventoryInbound(std::span<const std::uint8_t> p){
    if(p.size()<2)return Bad();
    const auto id=Get16(p,0);
    if(id==914||id==915){
        if(p.size()!=(id==914?11u:3u))return Bad();
        if(id==914){
            const auto lock=[&](unsigned at){return std::int32_t(std::uint32_t(p[at])|(std::uint32_t(p[at+1])<<8)|(std::uint32_t(p[at+2])<<16)|(std::uint32_t(p[at+3])<<24));};
            const auto a=lock(3),b=lock(7);
            if(a < -1 || a > 4 || b < -1 || b > 4 || (a>=0 && a==b))return Bad();
        }
        Bytes b(p.size()+4,0);Put16(b,0,511);Put16(b,2,static_cast<std::uint16_t>(b.size()));Put16(b,4,id);
        std::copy(p.begin()+2,p.end(),b.begin()+6);return {Status::Ok,std::move(b)};
    }
    if(id>=72&&id<=77){
        const std::size_t length=(id==72||id==76)?8u:(id==74||id==75)?5u:4u;
        if(p.size()!=length||(p[2]!=CONSLOT_DEFAULT&&(p[2]!=CONSLOT_EQUIPPED||p[3]!=0)))return Bad();
        if((id==74&&p[4]!=1)||(id==75&&p[4]>1))return Bad();
        Bytes b(p.size()+4,0);Put16(b,0,511);Put16(b,2,static_cast<std::uint16_t>(b.size()));Put16(b,4,id);
        std::copy(p.begin()+2,p.end(),b.begin()+6);return {Status::Ok,std::move(b)};
    }
    if(id==95||id==96||id==71){
        const auto expected=id==95?4u:id==96?12u:6u;
        if(p.size()!=expected||p[2]!=CONSLOT_DEFAULT||(id==71&&(p[4]!=CONSLOT_DEFAULT||p[3]==p[5])))return Bad();
        Bytes b(p.size()+4,0);Put16(b,0,511);Put16(b,2,static_cast<std::uint16_t>(b.size()));Put16(b,4,id);
        std::copy(p.begin()+2,p.end(),b.begin()+6);return {Status::Ok,std::move(b)};
    }
    if(id==68||id==69){
        if(p.size()!=(id==68?7u:5u)||p[2]!=CONSLOT_DEFAULT||p[4]>=3||(id==68&&p[5]!=CONSLOT_DEFAULT))return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,id==68?ExternalMessage::c2g_add_soul:ExternalMessage::c2g_remove_soul);
        return {Status::Ok,std::move(b)};
    }
    if(id==79||id==80||id==83||id==93||id==94||id==242){
        if(id==242&&(p.size()!=4||(p[2]!=CONSLOT_DEFAULT&&p[2]!=CONSLOT_EQUIPPED)))return Bad();
        if(id==93&&(p.size()!=8||(p[2]!=CONSLOT_DEFAULT&&p[2]!=CONSLOT_EQUIPPED)))return Bad();
        if(id==94&&p.size()!=2)return Bad();
        if(p.size()!=(id==79?14u:id==93?8u:id==242?4u:2u))return Bad();
        // Preserve selected bag slots: the legacy native put-in packet has none.
        Bytes b(p.size()+4,0);Put16(b,0,511);Put16(b,2,static_cast<std::uint16_t>(b.size()));Put16(b,4,id);
        std::copy(p.begin()+2,p.end(),b.begin()+6);return {Status::Ok,std::move(b)};
    }
    Bytes adapted(p.begin(),p.end());
    if((id==44 || id==46) && p.size()>=6){
        EquipmentSlotToNative(adapted[2],adapted[3]);EquipmentSlotToNative(adapted[4],adapted[5]);
    } else if((id==45||id==53||id==55||id==70||id==86) && p.size()>=4) {
        EquipmentSlotToNative(adapted[2],adapted[3]);
    }
    p=adapted;
    if(id==87){
        static_assert(sizeof(ExternalMessage::C2G_COMPOSE)==6);
        if(p.size()!=6)return Bad();
        const auto formula=std::uint32_t(p[2])|(std::uint32_t(p[3])<<8)|(std::uint32_t(p[4])<<16)|(std::uint32_t(p[5])<<24);
        if(formula==0||formula>0x7fffffffu)return Bad();
        // Resolve the actual recipe and enforce materials/space at the native bag.
        Bytes b(p.begin(),p.end());Put16(b,0,ExternalMessage::c2g_compose);
        return {Status::Ok,std::move(b)};
    }
    if(id==198){
        // WS equipment remake has the native advanced-gamble type/level pair.
        static_assert(sizeof(ExternalMessage::C2G_GAMBLE_ADVANCE)==10);
        if(p.size()!=10)return Bad();
        const auto type=std::uint32_t(p[2])|(std::uint32_t(p[3])<<8)|(std::uint32_t(p[4])<<16)|(std::uint32_t(p[5])<<24);
        const auto level=std::uint32_t(p[6])|(std::uint32_t(p[7])<<8)|(std::uint32_t(p[8])<<16)|(std::uint32_t(p[9])<<24);
        if(type>egtEquipBracelet||level>2)return No();
        Bytes b(p.begin(),p.end());Put16(b,0,ExternalMessage::c2g_gamble_advance);
        return {Status::Ok,std::move(b)};
    }
    if(id==70){
        // Actual WS shipping sender 0x140D683D0: byte container, byte slot,
        // signed int32 material ID. Native RuneItem is registered as ID163.
        static_assert(sizeof(ExternalMessage::C2G_RUNE_ITEM)==8);
        if(p.size()!=8||!Container(p[2]))return Bad();
        const std::uint32_t material=std::uint32_t(p[4])|(std::uint32_t(p[5])<<8)|
            (std::uint32_t(p[6])<<16)|(std::uint32_t(p[7])<<24);
        if(material==0||material>0x7fffffffu)return Bad();
        // The authoritative bag path checks the actual slot, weapon, material,
        // ownership, NPC interaction, class, funds and existing rune pool.
        Bytes b(p.begin(),p.end());Put16(b,0,ExternalMessage::c2g_rune_item);
        return {Status::Ok,std::move(b)};
    }
    if(id==46){
        static_assert(sizeof(ExternalMessage::C2G_SPLIT_ITEM)==8);
        if(p.size()!=8||!Container(p[2])||!Container(p[4])||Get16(p,6)==0)return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,ExternalMessage::c2g_split_item);return {Status::Ok,std::move(b)};
    }
    if(id==53||id==55){
        if(p.size()!=4||!Container(p[2]))return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,static_cast<std::uint16_t>(id==53?ExternalMessage::c2g_repair_item:ExternalMessage::c2g_special_repair_item));
        return {Status::Ok,std::move(b)};
    }
    if(id==54){
        if(p.size()!=2)return Bad();Bytes b(p.begin(),p.end());Put16(b,0,ExternalMessage::c2g_repair_all_equipped_item);
        return {Status::Ok,std::move(b)};
    }
    if(id==57){
        if(p.size()!=4)return Bad();
        if((p[2]!=CONSLOT_DEFAULT&&p[2]!=CONSLOT_BANK&&p[2]!=CONSLOT_RESOURCE)||p[3]==0)return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,ExternalMessage::c2g_buy_container_slot);return {Status::Ok,std::move(b)};
    }
    if(id==58){
        if(p.size()!=3||!Container(p[2]))return Bad();Bytes b(p.begin(),p.end());Put16(b,0,ExternalMessage::c2g_organize_bag);
        return {Status::Ok,std::move(b)};
    }
    if(id==86){
        // The UI selects a bag and one slot. Never use its option byte as
        // a count or as a second slot. Only GS may consume the selected item.
        if(p.size()!=5)return Bad();
        if(p[2]!=1)return No();
        Bytes b{0,0,p[2],p[3]};Put16(b,0,ExternalMessage::c2g_decompose);
        return {Status::Ok,std::move(b)};
    }
    if(Get16(p,0)==45){
        static_assert(sizeof(ExternalMessage::C2G_USE_ITEM)==4);
        if(p.size()!=sizeof(ExternalMessage::C2G_USE_ITEM)||!Container(p[2]))return Bad();
        // Real native item/script/cooldown/count checks and consume/heal effects.
        Bytes b(p.begin(),p.end());Put16(b,0,ExternalMessage::c2g_use_item);
        return {Status::Ok,std::move(b)};
    }
    if(Get16(p,0)!=44)return No();
    static_assert(sizeof(ExternalMessage::C2G_MOVE_ITEM)==6);
    if(p.size()!=sizeof(ExternalMessage::C2G_MOVE_ITEM))return Bad();
    if(!Container(p[2])||!Container(p[4]))return Bad();
    // src container/slot, dst container/slot have the same order. No client
    // item ID, class/level override, invented target slot or local equip ACK.
    // CItemBag::MoveItem validates actual item, slot, bank access, role state,
    // ownership, class/level/sex/attribute restrictions and equipment weight.
    Bytes b(p.begin(),p.end());Put16(b,0,ExternalMessage::c2g_move_item);
    return {Status::Ok,std::move(b)};
}
Result EncodeInventoryOutbound(std::span<const std::uint8_t> p,const InventorySettings& settings){
    if(p.size()<2)return Bad();const auto id=Get16(p,0);
    if(id==ExternalMessage::g2c_compose){
        static_assert(sizeof(ExternalMessage::G2C_COMPOSE)==7);
        if(p.size()!=7||p[2]>2)return Bad();
        const auto item=std::uint32_t(p[3])|(std::uint32_t(p[4])<<8)|(std::uint32_t(p[5])<<16)|(std::uint32_t(p[6])<<24);
        if(item>0x7fffffffu||(p[2]&&item==0))return Bad();
        // Native 0/1/2 means failure/success/double; preserve authoritative ID.
        Bytes b(p.begin(),p.end());Put16(b,0,261);
        return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_repair_item){
        if(p.size()!=2)return Bad();return {Status::Ok,Bytes{134,0}};
    }
    if(id==ExternalMessage::g2c_container_size_change){
        if(p.size()!=4||(p[2]!=CONSLOT_DEFAULT&&p[2]!=CONSLOT_BANK&&p[2]!=CONSLOT_RESOURCE))return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,137);return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_add_soul||id==ExternalMessage::g2c_remove_soul){
        if(p.size()!=3)return Bad();Bytes b(p.begin(),p.end());Put16(b,0,id==ExternalMessage::g2c_add_soul?253:254);return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_weapon_level_up_put_in||id==ExternalMessage::g2c_weapon_level_up_take_out){
        if(p.size()!=2)return Bad();Bytes b(2,0);Put16(b,0,id==ExternalMessage::g2c_weapon_level_up_put_in?256:257);return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_weapon_level_up_result){
        if(p.size()!=3||p[2]>1)return Bad();/* Native 1=success; WS 0=success, 1=broken. */ Bytes b{2,1,static_cast<std::uint8_t>(p[2] ? 0 : 1)};return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_gamble){
        static_assert(sizeof(ExternalMessage::G2C_GAMBLE)==10);
        if(p.size()!=10)return Bad();
        ExternalMessage::G2C_GAMBLE result{};std::memcpy(&result,p.data(),sizeof(result));
        if(result.nResult!=0&&result.nResult!=1)return Bad();
        if((result.nResult==1 && result.nItemID<=0)||(result.nResult==0 && result.nItemID!=0))return Bad();
        Bytes b(14,0);Put16(b,0,293);
        std::copy(p.begin()+2,p.end(),b.begin()+2);
        b[10]=result.nResult==1?8:0;
        return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_rune_item){
        static_assert(sizeof(ExternalMessage::G2C_RUNE_ITEM)==3);
        if(p.size()!=3)return Bad();
        auto state=settings.refinement;
        if(!state)return No();
        // RuneItem sends errSuccess only AFTER the authoritative weapon
        // change. WS255 carries the two real rune IDs, not the native result byte.
        if(p[2]!=errSuccess||!state->pending||!state->ready){state->Reset();return No();}
        Bytes b(6,0);Put16(b,0,255);Put16(b,2,state->runes[0]);Put16(b,4,state->runes[1]);
        state->Reset();return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_item_change){
        constexpr auto prefix=sizeof(ExternalMessage::G2C_ITEM_CHANGE);static_assert(prefix==4);
        if(p.size()<prefix+28||p.size()>65535||Get16(p,2)!=p.size())return Bad();
        if(!settings.encodeItemRecord)return No();
        std::size_t used=0;auto record=settings.encodeItemRecord(p.subspan(prefix),used);
        if(record.status!=Status::Ok)return record;
        // Reject a broken/partial converter rather than emitting a phantom item.
        if(used!=p.size()-prefix||!record.packets.empty()||record.bytes.size()<38||
           record.bytes.size()>65535-prefix||record.bytes[0]!=15)return Bad();
        if(settings.refinement)ObserveRefinedWeapon(*settings.refinement,record.bytes);
        Bytes b(prefix+record.bytes.size());Put16(b,0,128);Put16(b,2,static_cast<std::uint16_t>(b.size()));
        std::copy(record.bytes.begin(),record.bytes.end(),b.begin()+prefix);
        return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_item_delete){
        if(p.size()!=sizeof(ExternalMessage::G2C_ITEM_DELETE))return Bad();
        if(!Container(p[2]))return Bad();
        Bytes b{130,0,p[2],p[3]};EquipmentSlotToWs(b[2],b[3]);return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_item_swap){
        if(p.size()!=sizeof(ExternalMessage::G2C_ITEM_SWAP))return Bad();
        if(!Container(p[2])||!Container(p[4]))return Bad();
        Bytes b{129,0,p[2],p[3],p[4],p[5]};EquipmentSlotToWs(b[2],b[3]);EquipmentSlotToWs(b[4],b[5]);return {Status::Ok,std::move(b)};
    }
    if(id==ExternalMessage::g2c_equip_dur_change){
        if(p.size()!=sizeof(ExternalMessage::G2C_EQUIP_DUR_CHANGE))return Bad();
        if(!Container(p[2]))return Bad();
        std::int32_t dur;std::memcpy(&dur,p.data()+4,sizeof(dur));if(dur<0)return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,143);EquipmentSlotToWs(b[2],b[3]);return {Status::Ok,std::move(b)};
    }
    return No();
}
}
