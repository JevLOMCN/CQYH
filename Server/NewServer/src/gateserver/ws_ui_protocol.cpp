#include "ws_ui_protocol.h"
#include <Windows.h>
#include "std_type.h"
#pragma warning(push)
#pragma warning(disable:4201) // legacy spell_def.h anonymous union
#include "spell_def.h"
#include "c2g_message.h"
#include "g2c_message.h"
#pragma warning(pop)
#include <array>
#include <utility>

namespace cqyh::ws {
namespace {
using Bytes = std::vector<std::uint8_t>;
std::uint16_t U16(std::span<const std::uint8_t> p, std::size_t n=0) {
    return std::uint16_t(p[n]) | (std::uint16_t(p[n+1]) << 8);
}
void Id(Bytes& p, std::uint16_t id) {p[0]=id&255; p[1]=id>>8;}
Result Bad() {return {Status::Malformed,{}};}
Result No() {return {Status::Unsupported,{}};}
Result Remap(std::span<const std::uint8_t> p, std::uint16_t id) {
    Bytes b(p.begin(),p.end());Id(b,id);return {Status::Ok,std::move(b)};
}
void RepairUnboundDefaultBar(Bytes& b) {
    constexpr unsigned main=2+25*4, extra=2+104*4;
    if(b[main]!=1)return;
    std::array<unsigned,80> empty{};unsigned count=0;
    for(auto block:std::array<std::pair<unsigned,unsigned>,2>{{{main,208},{extra,36}}}) {
        for(unsigned i=block.first+1;i+3<=block.first+block.second;i+=3) {
            if(!(b[i]&0x80)){empty[count++]=i;continue;}
            const auto vk=b[i+1],fn=b[i+2];
            // This migration only repairs a wholly absent original12-slot
            // binding set. Never change partial/custom bindings or take keys
            // already assigned to another function.
            if(fn<12||fn>=75||(vk>=0x70&&vk<=0x75)||(vk>=0x31&&vk<=0x36))return;
        }
    }
    if(count<12)return;
    for(unsigned slot=0;slot<12;++slot) {
        const auto i=empty[slot];b[i]=0x80;
        b[i+1]=static_cast<std::uint8_t>(slot<6?0x70+slot:0x31+slot-6);
        b[i+2]=static_cast<std::uint8_t>(slot);
    }
}
}
std::optional<std::uint8_t> UiActiveSlotToNative(std::uint8_t slot) {
    if(slot<8||slot>=8+(qssActiveEnd-qssActiveBegin))return std::nullopt;
    return static_cast<std::uint8_t>(slot-8+qssActiveBegin);
}
std::optional<std::uint8_t> UiActiveSlotToWs(std::uint8_t slot) {
    if(slot<qssActiveBegin||slot>=qssActiveEnd)return std::nullopt;
    return static_cast<std::uint8_t>(slot-qssActiveBegin+8);
}
Result DecodeUiInbound(std::span<const std::uint8_t> p) {
    if(p.size()<2)return Bad();
    switch(U16(p)) {
    case 38:
        // WS peaceful/guild/team/all/justice share native values0..4.
        // Enemy6 has its own hostile-guild policy; never use native mentor5.
        if(p.size()!=3)return Bad();
        if(p[2]>6||p[2]==5)return No();
        return Remap(p,ExternalMessage::c2g_change_pk_mode);
    case 183: // WS return-to-login request; GS retains its normal logout delay/save.
        if(p.size()!=sizeof(ExternalMessage::C2G_LOGOUT))return Bad();
        return Remap(p,ExternalMessage::c2g_logout);
    case 190:
        if(p.size()!=3||p[2]>2)return Bad();
        // Both profiles:0 toggle,1 rest,2 fight. Native updates all owned pets.
        return Remap(p,ExternalMessage::c2g_change_pet_state);
    case 24: // Death panel -> authoritative native TryRevive (fees/wait/map).
        if(p.size()!=3)return Bad();
        if(p[2]==0||p[2]>4)return No();
        {
            auto result=Remap(p,ExternalMessage::c2g_revive);
            if(p[2]==4)result.bytes[2]=1;
            return result;
        }
    case 117: // WS NPC instance ID -> existing native CanInteract/Interact/Lua path.
        if(p.size()!=sizeof(ExternalMessage::C2G_INTERACT_WITH_NPC))return Bad();
        return Remap(p,ExternalMessage::c2g_interact_with_npc);
    case 119: // Selection remains bound to the native role's current interaction NPC.
        if(p.size()!=sizeof(ExternalMessage::C2G_SELECT_DIALOG_OPTION))return Bad();
        return Remap(p,ExternalMessage::c2g_select_dialog_option);
    case 31: // selected target object, native C2G_SELECT_FOCUS.
        if(p.size()!=6)return Bad();
        return Remap(p,30);
    case 32: // WS direct cast: ushort spell, byte level, target object, XYZ.
        if(p.size()!=sizeof(ExternalMessage::C2G_DIRECTLY_CAST_SPELL))return Bad();
        if(U16(p,2)==0)return No();
        return Remap(p,ExternalMessage::c2g_directly_cast_spell);
    case 33: // WS toggle skill -> native C2G_CAST_SWITCH_SPELL.
        if(p.size()!=4||U16(p,2)==0)return Bad();
        return Remap(p,32);
    case 34: { // Shipping producer confirms byte5 is rotateToTarget, not unused.
        if(p.size()!=16||U16(p,2)==0||p[5]>1)return Bad();
        return Remap(p,33); // Preserve valid0/1 for the native cast/facing checks.
    }
    case 39: { // WS equip skill: byte slot, ushort spell; native C2G_EQUIP_SPELL=38.
        if(p.size()!=5)return Bad();
        const auto slot=UiActiveSlotToNative(p[2]);
        if(!slot)return No();
        auto result=Remap(p,38);result.bytes[2]=*slot;return result;
    }
    case 40: // Reference stance request: byte on, byte trigger-action.
        if(p.size()!=sizeof(ExternalMessage::C2G_COMBAT_POSE_SWITCH))return Bad();
        if(p[2]>1)return No();
        return Remap(p,ExternalMessage::c2g_combat_pose_switch);
    case 137: { // WS upload: ushort length, repeated {byte index,uint32 value}.
        if(p.size()<9||p.size()>4+256*5||U16(p,2)!=p.size()||(p.size()-4)%5)return Bad();
        std::array<bool,256> seen{};
        // Validate the entire upload before returning any mutations.
        for(std::size_t i=4;i<p.size();i+=5) {
            if(p[i]>=seen.size()||seen[p[i]])return Bad();
            seen[p[i]]=true;
        }
        Result out{Status::Ok,{}};
        for(std::size_t i=4;i<p.size();i+=5) {
            // WS reserves these two slots for reference-server membership.
            // They must neither update native settings nor fabricate benefits.
            if(p[i]==121||p[i]==122)continue;
            Bytes b(7);Id(b,98);
            for(unsigned j=0;j<5;++j)b[2+j]=p[i+j];
            out.packets.push_back(std::move(b));
        }
        return out.packets.empty()?No():out;
    }
    default:return No();
    }
}
Result EncodeUiOutbound(std::span<const std::uint8_t> p) {
    if(p.size()<2)return Bad();
    switch(U16(p)) {
    case ExternalMessage::g2c_logout_timer:
        if(p.size()!=sizeof(ExternalMessage::G2C_LOGOUT_TIMER)||p[2]>1)return Bad();
        return Remap(p,279);
    case ExternalMessage::g2c_sync_pk_mode:
        if(p.size()!=sizeof(ExternalMessage::G2C_SYNC_PK_MODE)||p[6]>6||p[6]==5)return No();
        return Remap(p,110);
    case ExternalMessage::g2c_combat_pose_switch: {
        if(p.size()!=sizeof(ExternalMessage::G2C_COMBAT_POSE_SWITCH)||p[6]>1)return Bad();
        // Preserve the authored animation request. Direct-cast32 below closes
        // the draw/sheath4000/4001 acknowledgement path instead of suppressing it.
        return Remap(p,105);
    }
    case 181: // role variables: packed ushort index + int32 value.
        if(p.size()<4||p.size()>65535||U16(p,2)!=p.size()||(p.size()-4)%6)return Bad();
        // Shape alone is insufficient. Native indices are also consumed by
        // server Lua and differ from WS activities/menu variables. No verified
        // shared index is registered yet; never export the whole native map.
        return No();
    case 182: { // all 128 client settings, including key bindings/action items.
        if(p.size()!=514)return Bad();
        auto result=Remap(p,186);
        for(unsigned i=2+121*4;i<2+123*4;++i)result.bytes[i]=0;
        // Verified Shipping SHA148c90fd: SyncClientVariables passes variables
        // +0x64 (slot25), length0xd0 to RestoreKey at RVA0x10cc5a0. That
        // routine rejects version0 before initializing menus/hotkeys. A wholly
        // unset key block needs version1 so the CLIENT builds its own defaults;
        // never transplant the old17..68 layout or overwrite custom bindings.
        constexpr unsigned begin=2+25*4, end=begin+0xd0;
        bool hasBindings=false;
        // Version0 is rejected even if unused words contain harmless defaults
        // (the real role31 had only slot33=1). Detect actual Using records,
        // rather than requiring every padding/default byte to be zero.
        for(unsigned i=begin+1;i+3<=end;i+=3)
            if(result.bytes[i]&0x80){hasBindings=true;break;}
        if(result.bytes[begin]==0&&!hasBindings)result.bytes[begin]=1;
        RepairUnboundDefaultBar(result.bytes);
        return result;
    }
    case 183: // byte type, ushort index, int32 referID, int32 value.
        if(p.size()!=13)return Bad();
        // Includes role/scene/quest namespaces. Freeze until each namespace,
        // index and referID meaning has an explicit compatibility mapping.
        return No();
    case 99: { // byte slot, ushort spell, byte rune, byte level.
        if(p.size()!=7)return Bad();
        const auto slot=UiActiveSlotToWs(p[2]);
        if(!slot)return No();
        auto result=Remap(p,100);result.bytes[2]=*slot;return result;
    }
    case 100: {
        // Native equip-rune100 and Shipping/C#101 both carry ushort spell,
        // byte rune and byte rank. Dropping it leaves the client on old rune.
        if(p.size()!=6)return Bad();
        return Remap(p,101);
    }
    default:return No();
    }
}
}
