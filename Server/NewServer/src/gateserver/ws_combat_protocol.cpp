#include "ws_combat_protocol.h"
#include <utility>

namespace cqyh::ws {
namespace {
using Bytes=std::vector<std::uint8_t>;
std::uint16_t U16(std::span<const std::uint8_t> p,std::size_t offset=0) {
    return static_cast<std::uint16_t>(p[offset]|(static_cast<unsigned>(p[offset+1])<<8));
}
void Put16(Bytes& p,std::size_t offset,std::uint16_t value) {
    p[offset]=static_cast<std::uint8_t>(value);p[offset+1]=static_cast<std::uint8_t>(value>>8);
}
Result Bad(){return {Status::Malformed,{}};}
Result No(){return {Status::Unsupported,{}};}
Result Fixed(std::span<const std::uint8_t> p,std::size_t size,std::uint16_t id) {
    if(p.size()!=size)return Bad();
    Bytes b(p.begin(),p.end());Put16(b,0,id);return {Status::Ok,std::move(b)};
}
void HolyWaterAlias(Bytes& bytes,std::size_t offset) {
    // 46020 is occupied by a native guild aura; 65020 is the isolated
    // server marker for the WS client's Strong Temptation Holy Water.
    if(U16(bytes,offset)==65020)Put16(bytes,offset,46020);
}
}
std::optional<std::uint16_t> CombatFlagsToWs(std::uint16_t flags) {
    if(flags&~0x01ffu)return std::nullopt;
    // The actual WS client maps bit5 to Result6 (ordinary hit), which drives
    // both its damage number and blood response. Native sfbNormal is emitted
    // only for a real ordinary hit; preserve it without inventing a hit when
    // the source flag is absent. Crit remains on the WS bit10 mapping below.
    auto out=static_cast<std::uint16_t>(flags&0x01feu);
    if(flags&1u)out|=0x0400u;
    return out;
}
Result EncodeCombatOutbound(std::span<const std::uint8_t> p) {
    if(p.size()<2)return Bad();
    switch(U16(p)) {
    case 52: {
        // Authoritative freeze/release, including the target's actual XYZ.
        // Do not infer control from HP changes or add a stun to ordinary hits.
        if(p.size()!=13 || !(p[2]|p[3]|p[4]|p[5]) || p[6]>1)return Bad();
        return Fixed(p,13,52);
    }
    case 88:return Fixed(p,9,89); // Actual learned skill: roleID, spellID, level.
    case 89:return Fixed(p,4,90); // Actual learned-spell removal, not a slot edit.
    case 107:return Fixed(p,10,109); // Real native cooldown ID and remaining ms.
    case 123:return Fixed(p,5,125); // Learned skill level changed.
    case 124:return Fixed(p,6,126); // Skill practice points changed.
    // Native nested MISSILE_APPEAR_DATA includes its two-byte reserved
    // header. Keep it: the WS123 object ID starts at4, not2.
    case 121: {
        if(p.size()!=30)return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,123);Put16(b,2,0);
        return {Status::Ok,std::move(b)};
    }
    case 122:return Fixed(p,18,124);
    case 106: {
        // Re-entering a region must also restore already existing missiles.
        // WS108 uses the native28-byte records; their nested headers are
        // reserved, and the native producer does not initialize those bytes.
        if(p.size()<4||p.size()>65535||U16(p,2)!=p.size()||(p.size()-4)%28)return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,108);
        for(std::size_t offset=4;offset<b.size();offset+=28)Put16(b,offset,0);
        return {Status::Ok,std::move(b)};
    }
    case 71: {
        auto result=Fixed(p,36,71);
        if(result.status==Status::Ok)for(std::size_t offset=6;offset<36;offset+=6)HolyWaterAlias(result.bytes,offset);
        return result;
    }
    case 114: {
        auto result=Fixed(p,21,116);
        if(result.status==Status::Ok)HolyWaterAlias(result.bytes,6);
        return result;
    }
    case 115:return Fixed(p,10,117); // Remove the actual instance, never its template ID.
    case 116: {
        auto result=Fixed(p,21,118);
        if(result.status==Status::Ok)HolyWaterAlias(result.bytes,6);
        return result;
    }
    case 117: {
        // Actual WS119 length table and reference producer reserve two final
        // bytes. The signed effect and real instance/caster/target stay native.
        if(p.size()!=20)return Bad();
        Bytes b(p.begin(),p.end());b.resize(22,0);Put16(b,0,119);
        return {Status::Ok,std::move(b)};
    }
    case 118: {
        // Self aura list uses the same15-byte records, including independent
        // instance IDs and remaining/maximum durations in milliseconds.
        if(p.size()<4||p.size()>65535||U16(p,2)!=p.size()||(p.size()-4)%15)return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,120);
        for(std::size_t offset=4;offset<b.size();offset+=15)HolyWaterAlias(b,offset);
        return {Status::Ok,std::move(b)};
    }
    case 103:return Fixed(p,10,104); // Real direct HP effect: objectID@2, signed delta@6.
    case 57: {
        // Native has four9-byte revival options followed by wait/killer.
        // Shipping WS57 puts wait/killer first and reserves five options.
        if(p.size()!=46)return Bad();
        Bytes b(55,0);Put16(b,0,57);
        for(unsigned i=0;i<8;++i)b[2+i]=p[38+i];
        for(unsigned i=0;i<36;++i)b[10+i]=p[2+i];
        // WS's extra immediate/current-position button uses the same native
        // current-position policy and price; it does not bypass TryRevive.
        for(unsigned i=0;i<9;++i)b[46+i]=p[11+i];
        b[46]=4;
        return {Status::Ok,std::move(b)};
    }
    case 55:case 56: {
        // Native and actual WS death/revive are both objectID@2/type@6.
        // These are lifecycle notifications from GS, never inferred from a
        // damage flag or client-side HP. Preserve corpse/revive policy byte.
        if(p.size()!=7)return Bad();
        if(!(p[2]|p[3]|p[4]|p[5]))return Bad();
        return Fixed(p,7,U16(p));
    }
    case 92:return Fixed(p,10,93); // precast: caster, spell, level, rune
    case 93:return Fixed(p,25,94); // prepare: target/XYZ, speed factors, serial
    case 94:case 95: {
        const bool extended=U16(p)==94;
        const std::size_t prefix=extended?16:15;
        if(p.size()<prefix||p.size()>65535||U16(p,2)!=p.size())return Bad();
        const auto count=p[prefix-1];
        if(p.size()!=prefix+static_cast<std::size_t>(count)*8)return Bad();
        Bytes b(p.begin(),p.end());Put16(b,0,extended?95:96);
        for(std::size_t i=0;i<count;++i) {
            const auto offset=prefix+i*8+4;
            const auto flags=CombatFlagsToWs(U16(p,offset));
            if(!flags)return No();
            Put16(b,offset,*flags);
        }
        return {Status::Ok,std::move(b)};
    }
    case 96: {
        if(p.size()!=28)return Bad();
        const auto flags=CombatFlagsToWs(U16(p,25));
        if(!flags)return No();
        Bytes b(p.begin(),p.end());Put16(b,0,97);Put16(b,25,*flags);
        // Real signed damage, parried damage, stiff time and effect serial stay
        // byte-for-byte native. There is no damage computation in this adapter.
        return {Status::Ok,std::move(b)};
    }
    case 97:return Fixed(p,13,98); // interruption includes the native break flag
    case 98:return Fixed(p,5,99);  // real cast-over releases client's cast state
    default:return No();
    }
}
}
