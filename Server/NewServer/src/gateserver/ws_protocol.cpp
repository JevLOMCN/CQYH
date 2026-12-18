#include "ws_title_duration_policy.h"
#include "ws_weapon_upgrade_points.h"
#include "ws_equipment_slots.h"
#include "../../inc/gameworld/ws_holy_policy.h"
#include "../../inc/gameworld/ws_bicheng_policy.h"
#include <Windows.h>
#include "std_type.h"
#include "ws_rune_presets.h"
#include "c2t_message.h"
#include "c2g_message.h"
#include "t2c_message.h"
#include "error_def.h"
#include "g2c_message.h"
#include "m2c_message.h"
#include "ws_protocol.h"
#include "ws_ui_protocol.h"
#include "ws_chat_protocol.h"
#include "ws_route_protocol.h"
#include "ws_combat_protocol.h"
#include "ws_shop_protocol.h"
#include "ws_commerce_protocol.h"
#include "ws_privilege_protocol.h"
#include "ws_appearance_protocol.h"
#include "ws_talent_protocol.h"
#include "ws_dragon_protocol.h"
#include <cstdlib>
#include "ws_inventory_protocol.h"
#include "ws_money_protocol.h"
#include "ws_role_detail_protocol.h"
#include "ws_team_protocol.h"
#include "ws_social_protocol.h"
#include "ws_achievement_protocol.h"
#include "ws_guild_protocol.h"
#include "ws_master_protocol.h"
#include "ws_rank_protocol.h"
#include "ws_quest_protocol.h"
#include "ws_reputation_protocol.h"
#include "ws_doodad_protocol.h"
#include "ws_drop_protocol.h"
#include "ws_role_lifecycle_protocol.h"
#include "ws_mount_protocol.h"
#include "ws_cinematic_protocol.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <utility>
#include "zlib.h"
namespace cqyh::ws {
namespace {
using Bytes = std::vector<std::uint8_t>;
// Shipping also reloads these capability bits from every gateway heartbeat.
// Both login and heartbeat must mask them, or timed promotions re-enable.
constexpr std::uint32_t kDisabledPromotions = (1u << 10) | (1u << 12);
constexpr std::uint8_t kReferenceSizes[] = {120,156,237,86,189,110,19,65,16,94,175,207,119,230,108,223,25,19,136,32,8,162,4,57,136,64,4,2,5,9,10,4,138,40,232,8,53,17,5,79,130,4,162,226,33,104,104,121,2,40,40,121,11,26,26,58,30,32,204,248,190,143,251,188,144,64,17,41,69,60,210,104,119,103,231,239,155,221,157,187,16,66,232,135,195,169,50,222,7,125,148,249,192,230,107,178,38,229,221,16,118,59,33,228,216,115,255,249,95,244,156,122,7,236,185,236,180,113,52,94,54,46,145,103,13,253,33,120,4,61,223,31,99,61,130,110,1,190,11,12,174,191,132,88,5,198,215,176,187,103,252,28,50,183,119,108,87,196,135,243,22,98,23,240,151,35,238,72,116,54,17,219,229,123,198,86,138,112,202,56,131,126,15,123,231,5,243,69,248,232,193,71,14,187,74,112,107,141,74,209,203,147,249,89,216,248,120,14,54,37,198,75,54,78,16,135,118,172,117,150,156,65,20,219,12,249,121,253,118,68,87,107,236,62,190,116,219,56,244,115,6,243,33,106,90,96,116,124,27,146,195,0,114,214,52,151,248,19,153,235,62,235,153,137,159,62,124,151,34,155,225,137,13,134,46,152,121,83,119,53,169,175,143,53,98,243,28,92,118,75,206,158,117,242,189,109,177,41,144,211,64,242,166,61,243,39,243,94,40,166,101,153,79,36,199,74,244,42,217,39,206,2,251,17,236,50,218,79,229,94,145,115,209,245,245,101,169,75,9,217,24,163,235,244,5,115,76,108,35,176,100,88,215,178,206,36,79,98,153,249,233,53,231,215,77,106,79,156,105,205,56,18,59,241,79,48,239,95,109,237,184,239,246,235,226,71,107,80,203,93,96,252,151,54,95,49,190,19,230,223,135,222,71,98,224,249,106,254,149,212,158,177,244,188,30,26,95,23,140,212,245,245,135,216,228,52,20,12,123,192,119,77,238,2,223,171,158,95,122,175,92,182,22,230,243,127,135,243,212,247,169,253,99,65,39,147,30,133,249,30,231,119,225,6,214,246,164,102,111,225,118,104,238,201,167,172,209,221,12,243,61,121,3,235,93,204,93,54,5,235,29,44,197,142,111,71,223,31,251,88,254,15,30,30,32,143,135,200,139,100,237,177,222,199,246,109,86,137,205,205,208,244,2,230,244,93,176,40,166,109,140,15,140,215,197,183,126,27,217,51,180,63,209,199,52,180,189,177,151,212,130,239,220,191,9,95,197,206,105,37,180,223,26,151,123,239,24,8,179,87,107,111,154,245,73,169,249,239,62,212,105,198,183,177,237,171,3,212,164,78,124,236,39,164,189,145,178,207,130,243,91,104,122,17,215,236,111,111,18,59,31,119,18,255,126,62,252,126,61,182,28,183,108,125,127,213,230,118,41,159,152,236,103,103,190,38,227,164,70,90,103,202,150,204,225,15,224,124,102,124,1,123,97,65,11,58,225,20,179,163,247,121,92,255,22,222,211,94,29,83,236,163,36,246,92,175,227,83,235,93,47,194,159,223,54,215,241,30,217,253,79,159,238,239,23,160,213,3,105};
void Put(Bytes& b, std::size_t off, std::uint64_t v, unsigned n) {
    for (unsigned i=0;i<n;++i) b[off+i]=static_cast<std::uint8_t>(v>>(8*i));
}
std::uint16_t Get16(std::span<const std::uint8_t> b,std::size_t o=0) {
    return static_cast<std::uint16_t>(b[o]|(static_cast<unsigned>(b[o+1])<<8));
}
bool Utf8(std::string_view s) {
    for (std::size_t i=0;i<s.size();) {
        const auto a=static_cast<unsigned char>(s[i++]);
        if(a<0x80) { if(!a) return false; continue; }
        unsigned n=0; std::uint32_t v=0, minimum=0;
        if(a>=0xc2&&a<=0xdf){n=1;v=a&31;minimum=0x80;}
        else if(a>=0xe0&&a<=0xef){n=2;v=a&15;minimum=0x800;}
        else if(a>=0xf0&&a<=0xf4){n=3;v=a&7;minimum=0x10000;}
        else return false;
        if(i+n>s.size())return false;
        while(n--){auto x=static_cast<unsigned char>(s[i++]);if((x&0xc0)!=0x80)return false;v=(v<<6)|(x&63);}
        if(v<minimum||v>0x10ffff||(v>=0xd800&&v<=0xdfff))return false;
    }
    return true;
}
bool NativeString(const char* p,std::size_t cap,std::string_view& s) {
    auto e=static_cast<const char*>(std::memchr(p,0,cap));
    if(!e)return false;s=std::string_view(p,static_cast<std::size_t>(e-p));return Utf8(s);
}
bool Role(Bytes& b,std::size_t o,const ExternalMessage::LOGIN_ROLE_DATA& r) {
    std::string_view name;
    if(!r.dwRoleID||r.byClass>6||r.bySex<1||r.bySex>2||
       !NativeString(r.szRoleName,sizeof(r.szRoleName),name)||name.empty())return false;
    Put(b,o,r.dwRoleID,4);std::copy(name.begin(),name.end(),b.begin()+o+4);
    // The reference does not write guild/name-gap bytes before offset 61; leave them zero.
    b[o+61]=r.byClass;b[o+62]=r.bySex;b[o+63]=r.byHairType;b[o+64]=r.byHairColor;
    b[o+65]=r.byFaceType;b[o+66]=r.bySkinColor;b[o+67]=r.byLevel;
    Put(b,o+68,static_cast<std::uint32_t>(r.nSceneTempID),4);b[o+72]=r.byRefineFx;
    for(unsigned i=0;i<3;++i)Put(b,o+73+i*4,static_cast<std::uint32_t>(r.nAvatar[i]),4);
    Put(b,o+85,r.dwSaveTime,4);Put(b,o+89,r.dwDeleteTime,4);
    // Byte 93 is reserved in the reference 94-byte description.
    return true;
}
Result Bad(){return {Status::Malformed,{}};}
Result Good(Bytes b){return {Status::Ok,std::move(b)};}
bool Date(std::string_view d) {
    if(d.size()!=10||d[4]!='-'||d[7]!='-')return false;
    for(unsigned i=0;i<10;++i)if(i!=4&&i!=7&&(d[i]<'0'||d[i]>'9'))return false;
    unsigned m=(d[5]-'0')*10+d[6]-'0', day=(d[8]-'0')*10+d[9]-'0';
    return m>=1&&m<=12&&day>=1&&day<=31;
}
template<class T> bool Read(std::span<const std::uint8_t> b,T& value) {
    if(b.size()!=sizeof(T))return false;std::memcpy(&value,b.data(),sizeof(T));return true;
}

std::uint32_t Get32(std::span<const std::uint8_t> b,std::size_t o){
    return static_cast<std::uint32_t>(b[o])|(static_cast<std::uint32_t>(b[o+1])<<8)|
           (static_cast<std::uint32_t>(b[o+2])<<16)|(static_cast<std::uint32_t>(b[o+3])<<24);
}
// The adapter targets the current Shipping enum, whose fields 2..64 match
// native CHAR_ATTR_TYPE exactly. Fields beyond the native enum are not invented.
bool SharedAttribute(std::uint8_t id){
    return id>=2&&id<=64; // Same-name native -> current Shipping enum; no guessed new fields.
}
Result Appear(const ExternalMessage::CHAR_APPEAR_DATA& d,std::uint8_t how){
    if(!d.dwCharID||d.byMoveState>=CMS_TOTAL||d.byLifePercent>100)return Bad();
    Bytes b(20,0);Put(b,0,60,2);b[2]=how;Put(b,3,d.dwCharID,4);b[7]=d.byMoveState;
    Put(b,8,d.wCurrentX,2);Put(b,10,d.wCurrentY,2);Put(b,12,d.wCurrentZ,2);Put(b,14,d.wFaceDirection,2);
    b[16]=d.byLifePercent;b[17]=d.byMountID;
    // Native flags/wing have no proven correspondence to reference inheritance/extra bytes.
    return Good(std::move(b));
}
Result PlayerAppearance(const ExternalMessage::G2C_SYNC_ROLE_DATA& d){
    std::string_view name,stall;
    if(!d.dwRoleID||d.byClass>6||d.bySex<1||d.bySex>2||
       !NativeString(d.szName,sizeof(d.szName),name)||name.empty()||
       !NativeString(d.szStallName,sizeof(d.szStallName),stall))return Bad();
    Bytes b(133,0);Put(b,0,64,2);Put(b,2,d.dwRoleID,4);b[7]=d.byClass;b[8]=d.bySex;
    b[9]=d.byHairType;b[10]=d.byHairColor;b[11]=d.byFaceType;
    // Reference writes int32 PK at14 then overwrites bytes15..18 with Unknown4[4] zeros.
    b[14]=static_cast<std::uint8_t>(d.dwPkValue);b[19]=d.byRefineFx;
    for(unsigned i=0;i<3;++i)Put(b,20+i*4,static_cast<std::uint32_t>(d.anAvatar[i]),4);
    Put(b,32,static_cast<std::uint32_t>(d.nMaxHp),4);Put(b,36,static_cast<std::uint32_t>(d.nMaxMp),4);
    b[45]=d.byTitleID;Put(b,46,d.dwCreateTime,4);b[50]=d.byStallState;
    std::copy(stall.begin(),stall.end(),b.begin()+51);std::copy(name.begin(),name.end(),b.begin()+84);
    Put(b,118,d.dwGuildID,4);return Good(std::move(b));
}
// Bounded version3 native ItemInfo reader. No ItemInfo::Load() call on untrusted/truncated buffers.
Result ItemRecord(std::span<const std::uint8_t> src,const LoginAckSettings& cfg,std::size_t& used){
    used=0;if(src.empty())return Bad();if(src[0]!=3&&src[0]!=4)return {Status::Unsupported,{}};
    if(src.size()<28)return Bad();const auto id=Get32(src,9),bits=Get32(src,24);
    if(id==0||src[13]>=CONSLOT_COUNT)return Bad();
    bool equip=src[13]==CONSLOT_EQUIPPED;
    if(cfg.isEquipmentTemplate)equip=equip||cfg.isEquipmentTemplate(id);
    else if(!equip)return {Status::Unsupported,{}};
    // Native six-rune IDs map into WS inscription group0; role signatures
    // still have no authenticated semantic adapter and remain unsupported.
    constexpr std::uint32_t allowed=0x5ffff;
    if((bits&~allowed)!=0||(!equip&&bits!=0))return {Status::Unsupported,{}};
    if(src[23]>BINDTYPE_BOT&&src[23]!=BINDTYPE_BINDED)return {Status::Unsupported,{}};
    std::size_t at=28;
    auto take=[&](std::size_t n){if(n>src.size()-at)return false;at+=n;return true;};
    std::uint8_t identified=0;std::array<std::uint16_t,5> random{};std::uint8_t luck=0;
    std::array<std::uint8_t,6> upgrade{};std::uint32_t sockets=0;std::array<std::uint32_t,3> souls{};
    std::array<std::uint16_t,6> runes{};std::uint32_t runeWash=0;
    if(bits&1){if(!take(1))return Bad();identified=src[at-1];}
    for(unsigned i=0;i<4;++i)if(bits&(2u<<i)){if(!take(2))return Bad();random[i]=Get16(src,at-2);}
    // ItemInfo::Save writes runes after random attributes and before luck.
    for(unsigned i=0;i<6;++i)if(bits&(0x20u<<i)){if(!take(2))return Bad();runes[i]=Get16(src,at-2);}
    if(bits&0x800){if(!take(1))return Bad();luck=src[at-1];}
    if(bits&0x1000){if(!take(6))return Bad();std::copy_n(src.begin()+at-6,6,upgrade.begin());if((upgrade[4]||upgrade[5])&&identified!=IDENTIFY_TYPE_LEVEL_UP)return {Status::Unsupported,{}}; /* Pending trial outcomes stay server-only. */}
    if(bits&0x2000){if(!take(4))return Bad();sockets=Get32(src,at-4);}
    for(unsigned i=0;i<3;++i)if(bits&(0x4000u<<i)){if(!take(4))return Bad();souls[i]=Get32(src,at-4);}
    // Native HAS_COST_MONEY is the final DWORD, after socket/soul fields.
    if(bits&0x40000){if(!take(4))return Bad();runeWash=Get32(src,at-4);}
    // Native v4 adds the dedicated fifth random attribute AFTER the v3 body.
    if(src[0]==4){if(!take(2))return Bad();random[4]=Get16(src,at-2);if(!equip||!random[4])return Bad();}
    auto wsBits=0x80000u|(bits&0x1f81e);
    const int holy=equip?cqyh::holy_stone::Level(id,sockets):0;
    if(holy){
        sockets&=cqyh::holy_stone::Colors;
        if(!sockets)wsBits&=~0x2000u;
        wsBits|=0x400001u;
    }
    if(equip&&(identified!=1||(bits&0x1e)!=0||random[4]!=0))wsBits|=1;
    Bytes b(34,0);b[0]=15;std::copy_n(src.begin()+1,23,b.begin()+1);EquipmentSlotToWs(b[13],b[14]);
    // WS serializes current binding, not the native future binding policy.
    // BOE/BOU/BOT remain unbound until native applies the respective action;
    // pickup has already converted BOP to BINDED before this notification.
    b[23]=src[23]==BINDTYPE_BINDED ? BINDTYPE_BINDED : BINDTYPE_NONE;
    const bool preset=equip&&cqyh::rune_presets::Tagged(runes[4]);
    const unsigned active=cqyh::rune_presets::Active(runes[4]);
    Put(b,24,equip?(preset?(0x300u|active):0x100u):0,2);Put(b,26,wsBits,4);Put(b,30,random[4]?1u:0u,4);
    auto append=[&](std::uint64_t value,unsigned n){auto pos=b.size();b.resize(pos+n);Put(b,pos,value,n);};
    if(wsBits&1)append(identified,1);
    for(unsigned i=0;i<4;++i)if(wsBits&(2u<<i))append(random[i],2);
    if(random[4])append(random[4],2);
    if(equip){
        // Shipping C13AF3..C13B74: header ushort bit8 enables group0; each
        // group is a ushort rune mask, DWORD wash counter, then selected
        // ushort IDs in ascending slot order. Native rune bits do not enter
        // the WS second flags word (wsBits above deliberately excludes them).
        if(preset){
            for(unsigned group=0;group<2;++group){
                const unsigned offset=group==active?0:2;
                const unsigned mask=(runes[offset]?1u:0u)|(runes[offset+1]?2u:0u);
                append(mask,2);append(group==active?runeWash:cqyh::rune_presets::InactiveProgress(runes[5]),4);
                for(unsigned i=0;i<2;++i)if(mask&(1u<<i))append(runes[offset+i],2);
            }
        }else{
            append((bits>>5)&0x3f,2);append(runeWash,4);
            for(unsigned i=0;i<6;++i)if(bits&(0x20u<<i))append(runes[i],2);
        }
    }
    if(wsBits&0x800)append(luck,1);
    if(wsBits&0x1000){
        const auto values=cqyh::weapon_points::Decode(upgrade[1],upgrade[2],upgrade[3],id);
        append(upgrade[0],1);append(0,1);
        for(int value:values)append(value,1);append(0,4);
    }
    if(wsBits&0x2000)append(sockets,4);
    for(unsigned i=0;i<3;++i)if(wsBits&(0x4000u<<i))append(souls[i],4);
    append(0,4); // lock time
    // Item19 B3B7C1 reads level (byte) and fail counter (ushort) after lock.
    // Reference success is a flat 5%. There is no native pity counter.
    if(holy){append(holy,1);append(0,2);}
    used=at;return Good(std::move(b));
}
Result Items(std::span<const std::uint8_t> p,const LoginAckSettings& cfg,bool roleEquipment){
    const std::size_t prefix=roleEquipment?sizeof(ExternalMessage::G2C_SYNC_ROLE_EQUIP_DATA):sizeof(ExternalMessage::G2C_SYNC_ITEM_BAG);
    if(p.size()<prefix||Get16(p,2)!=p.size())return Bad();
    const auto count=p[prefix-1]; // Both native structs end in item count.
    Bytes b(roleEquipment?41:10,0);Put(b,0,roleEquipment?35:17,2);
    if(roleEquipment){Put(b,4,Get32(p,4),4);b[40]=count;}
    std::size_t off=prefix;
    for(unsigned i=0;i<count;++i){
        std::size_t used=0;auto item=ItemRecord(p.subspan(off),cfg,used);
        if(item.status!=Status::Ok)return item;
        if(used==0||used>p.size()-off)return Bad();off+=used;
        if(b.size()+item.bytes.size()>65535)return Bad();b.insert(b.end(),item.bytes.begin(),item.bytes.end());
    }
    if(off!=p.size())return Bad();Put(b,2,b.size(),2);return Good(std::move(b));
}
} // namespace
std::optional<std::uint16_t> ClientPacketSize(std::uint16_t id) {
    // All 309 reference attributes, 308 distinct IDs. Duplicate30 has identical length6.
    // This is framing knowledge, not an authorization/dispatch allowlist.
    switch(id) {
    case CurrentMountProfileRequest:return 2; // Connection profile only, before role selection.
    case 914:return 11; // Owned TopGrade refine, actual current343.
    case 915:return 3;  // Owned TopGrade apply, actual current304.
    case 904:return 10; // Owned current ranking type/page, distinct from legacy604.
    case 910:return 0; // Owned current dragon request carrier; legacy boundaries stay unchanged.
    case 906:return 0; // Owned current appearance request carrier.
    case 1013:return 2; // WS launcher read-only status request, separate from game profile.
    case 8:return 8;
    case 10:return 6;
    case 11:return 2;
    case 12:return 10;
    case 13:return 396;
    case 14:return 10;
    case 15:return 2;
    case 16:return 8;
    case 17:return 6;
    case 18:return 6;
    case 19:return 10;
    case 20:return 22;
    case 21:return 6;
    case 22:return 6;
    case 23:return 6;
    case 24:return 3;
    case 25:return 2;
    case 30:return 6;
    case 31:return 6;
    case 32:return 15;
    case 33:return 4;
    case 34:return 16;
    case 38:return 3;
    case 39:return 5;
    case 40:return 4;
    case 44:return 6;
    case 45:return 4;
    case 46:return 8;
    case 47:return 6;
    case 48:return 7;
    case 49:return 12;
    case 50:return 6;
    case 51:return 2;
    case 52:return 3;
    case 53:return 4;
    case 54:return 2;
    case 55:return 4;
    case 57:return 4;
    case 58:return 3;
    case 60:return 4;
    case 61:return 2;
    case 65:return 6;
    case 67:return 10;
    case 68:return 7;
    case 69:return 5;
    case 70:return 8;
    case 71:return 6;
    case 72:return 8;
    case 73:return 4;
    case 74:return 5;
    case 75:return 5;
    case 76:return 8;
    case 77:return 4;
    case 78:return 11;
    case 79:return 14;
    case 80:return 2;
    case 81:return 14;
    case 82:return 2;
    case 83:return 2;
    case 84:return 2;
    case 86:return 5;
    case 87:return 6;
    case 88:return 20;
    case 89:return 22;
    case 90:return 3;
    case 91:return 4;
    case 93:return 8;
    case 94:return 2;
    case 95:return 4;
    case 96:return 12;
    case 97:return 5;
    case 98:return 3;
    case 99:return 6;
    case 100:return 2;
    case 101:return 3;
    case 102:return 12;
    case 103:return 2;
    case 104:return 2;
    case 105:return 2;
    case 106:return 2;
    case 107:return 11;
    case 108:return 3;
    case 109:return 35;
    case 110:return 3;
    case 111:return 6;
    case 112:return 17;
    case 113:return 14;
    case 114:return 10;
    case 115:return 6;
    case 116:return 6;
    case 117:return 6;
    case 119:return 6;
    case 123:return 2; // Explore current grid, no quest ID or coordinates.
    case 128:return 6;
    case 129:return 18;
    case 130:return 5;
    case 131:return 0;
    case 134:return 3;
    case 135:return 28;
    case 137:return 0;
    case 140:return 2;
    case 141:return 10;
    case 142:return 6;
    case 145:return 3;
    case 146:return 2;
    case 147:return 6;
    case 148:return 6;
    case 149:return 6;
    case 150:return 6;
    case 151:return 2;
    case 152:return 2;
    case 153:return 2;
    case 154:return 2;
    case 155:return 6;
    case 156:return 6;
    case 157:return 6;
    case 158:return 3;
    case 160:return 2;
    case 161:return 0;
    case 163:return 6;
    case 164:return 3;
    case 165:return 8;
    case 166:return 8;
    case 167:return 7;
    case 168:return 12;
    case 169:return 11;
    case 172:return 7;
    case 176:return 0;
    case 177:return 2;
    case 178:return 3;
    case 181:return 6;
    case 182:return 6;
    case 183:return 2;
    case 187:return 9;
    case 188:return 2;
    case 189:return 3;
    case 190:return 3;
    case 191:return 2;
    case 196:return 2;
    case 198:return 10;
    case 199:return 2;
    case 200:return 6;
    case 201:return 2;
    case 202:return 6;
    case 203:return 2;
    case 204:return 2;
    case 205:return 10;
    case 206:return 10;
    case 207:return 2;
    case 209:return 6;
    case 211:return 50;
    case 212:return 2;
    case 213:return 10;
    case 214:return 6;
    case 215:return 6;
    case 216:return 4;
    case 217:return 3;
    case 218:return 3;
    case 219:return 5;
    case 220:return 10;
    case 221:return 11;
    case 222:return 4;
    case 223:return 4;
    case 224:return 6;
    case 225:return 2;
    case 226:return 3;
    case 227:return 4;
    case 232:return 6;
    case 233:return 19;
    case 234:return 2;
    case 235:return 10;
    case 236:return 6;
    case 238:return 8;
    case 239:return 4;
    case 241:return 6;
    case 242:return 4;
    case 243:return 7;
    case 244:return 6;
    case 247:return 10;
    case 248:return 2;
    case 249:return 6;
    case 252:return 3;
    case 253:return 7;
    case 254:return 3;
    case 255:return 6;
    case 256:return 6;
    case 257:return 10;
    case 258:return 6;
    case 259:return 10;
    case 260:return 22;
    case 261:return 7;
    case 262:return 4;
    case 263:return 4;
    case 264:return 2;
    case 900:return 26;
    case 901:return 386;
    case 902:return 20;
    case 903:return 66;
    case 265:return 25;
    case 266:return 11;
    case 267:return 282;
    case 269:return 6;
    case 270:return 16;
    case 271:return 2;
    case 272:return 2;
    case 273:return 2;
    case 274:return 6;
    case 275:return 6;
    case 276:return 2;
    case 277:return 6;
    case 278:return 22;
    case 279:return 2;
    case 281:return 4;
    case 282:return 8;
    case 283:return 4;
    case 284:return 6;
    case 286:return 6;
    case 287:return 3;
    case 290:return 3;
    case 513:case 515:return 10;
    case 516:return 6;
    case 517:return 6;
    case 519:return 44;
    case 520:return 6;
    case 521:return 7;
    case 522:return 38;
    case 523:return 6;
    case 524:return 7;
    case 525:return 40;
    case 526:return 0;
    case 527:return 6;
    case 528:return 6;
    case 529:return 0;
    case 530:return 2;
    case 532:return 2;
    case 533:return 2;
    case 534:return 6;
    case 535:return 6;
    case 536:return 6;
    case 538:return 7;
    case 539:return 6;
    case 540:return 6;
    case 542:return 2;
    case 543:return 6;
    case 544:return 2;
    case 545:return 0;
    case 546:return 2;
    case 547:return 0;
    case 548:return 2;
    case 549:return 14;
    case 550:return 14;
    case 551:return 14;
    case 552:return 10;
    case 553:return 7;
    case 554:return 2;
    case 555:return 31;
    case 556:return 31;
    case 557:return 2;
    case 558:return 7;
    case 559:return 34;
    case 560:return 7;
    case 561:return 2;
    case 562:return 0;
    case 563:return 0;
    case 564:return 7;
    case 565:return 7;
    case 566:return 6;
    case 567:return 6;
    case 568:return 29;
    case 569:return 2;
    case 570:return 7;
    case 571:return 6;
    case 572:return 5;
    case 573:return 6;
    case 574:return 2;
    case 579:return 27;
    case 580:return 2;
    case 581:return 6;
    case 582:return 6;
    case 583:return 7;
    case 584:return 28;
    case 588:return 38;
    case 598:return 2;
    case 599:return 6;
    case 600:return 42;
    case 602:return 2;
    case 603:return 2; // Mall sale feed must pass Asio framing before business dispatch.
    case 604:return 10;
    case 610:return 9;
    case 612:return 2;
    case 613:return 4;
    case 614:return 3;
    case 615:return 6;
    case 616:return 6;
    case 618:return 9;
    case 619:return 10;
    case 620:return 10;
    case 621:return 2;
    case 624:return 6;
    case 628:return 10;
    case 637:return 2;
    case 642:return 4;
    case 644:return 0;
    case 650:return 10;
    case 651:return 0;
    case 1001:return 164;
    case 1002:return 40;
    case 1003:return 6;
    case 1004:return 6;
    case 1005:return 6;
    case 1006:return 6;
    case 1007:return 6;
    case 1008:return 38;
    case 1022:return 0;
    case 908:return 0;
    default:return std::nullopt;
    }
}
Result DecodeCreateRole(std::span<const std::uint8_t> wire) {
    if(wire.size()!=40||Get16(wire)!=1002)return Bad();
    auto name=std::span(wire).subspan(2,32);auto end=std::find(name.begin(),name.end(),0);
    if(end==name.end())return Bad();
    std::size_t n=static_cast<std::size_t>(end-name.begin());
    if(n==0||n>=ROLE_NAME_LEN||!Utf8(std::string_view(reinterpret_cast<const char*>(name.data()),n)))return Bad();
    if(wire[34]>2||wire[35]>6)return Bad();
    ExternalMessage::C2T_CREATE_ROLE r{};r.wMsg=1002;
    std::memcpy(r.szRoleName,name.data(),n);r.bySex=wire[34]==0?1:wire[34];
    r.byClass=wire[35];r.byHairType=wire[36];r.byHairColor=wire[37];r.byFaceType=wire[38];r.bySkinColor=0;
    Bytes b(sizeof(r));std::memcpy(b.data(),&r,sizeof(r));return Good(std::move(b));
}
Result EncodeStatus(std::uint8_t state, std::uint32_t activeSessions) {
    if(state>2)return Bad();Bytes b(8,0);Put(b,0,1014,2);b[2]=1;b[3]=state;Put(b,4,activeSessions,4);return Good(std::move(b));
}
Result DecodeInbound(std::span<const std::uint8_t> wire) {
    if(wire.size()<2)return Bad();auto id=Get16(wire);auto length=ClientPacketSize(id);
    if(!length)return {Status::Unsupported,{}};
    if(*length?wire.size()!=*length:(wire.size()<4||Get16(wire,2)!=wire.size()))return Bad();
    switch(id){
    case 1002:return DecodeCreateRole(wire);
    case 12:case 642:{
        // Both reference handlers enter the scene: legacy12 is10B, current
        // Shipping642 is4B. Neither reads an error code from its opaque body.
        ExternalMessage::C2G_LOADFINISH v{};v.wMsg=12;v.nErrCode=1;
        Bytes b(sizeof(v));std::memcpy(b.data(),&v,sizeof(v));return Good(std::move(b));
    }
    case 11:{
        static_assert(sizeof(ExternalMessage::C2G_LEAVE_SCENE)==2);
        Bytes msg(2,0); Put(msg,0,ExternalMessage::c2g_leave_scene,2);
        return Good(std::move(msg));
    }
    case 10:case 14:case 16:case 17:case 18:case 19:case 23:
        // Confirmed matching field order, including run's Y-before-X on both profiles.
        // Teleport22 is deliberately dispatched separately with real scene
        // context, because the WS link ID is not the native portal origin ID.
        return Good(Bytes(wire.begin(),wire.end()));
    case 30:{
        static_assert(sizeof(ExternalMessage::C2G_ROLE_MINE)==6);
        Bytes b(wire.begin(),wire.end());Put(b,0,ExternalMessage::c2g_role_mine,2);
        return Good(std::move(b));
    }
    case 22:return {Status::Unsupported,{}}; // Requires real per-session scene and generated link->origin mapping at Gate.
    case 191: {
        Bytes b(wire.begin(), wire.end());
        Put(b, 0, ExternalMessage::c2g_checkin, 2);
        return Good(std::move(b));
    }
    case 131:case 529:return DecodeChatInbound(wire);
    default:{
        auto appearance=DecodeAppearanceInbound(wire);if(appearance.status!=Status::Unsupported)return appearance;
        auto mount=DecodeMountInbound(wire);if(mount.status!=Status::Unsupported)return mount;
        auto lifecycle=DecodeRoleLifecycleInbound(wire);if(lifecycle.status!=Status::Unsupported)return lifecycle;
        auto drop=DecodeDropInbound(wire);if(drop.status!=Status::Unsupported)return drop;
        auto doodad=DecodeDoodadInbound(wire);if(doodad.status!=Status::Unsupported)return doodad;
        auto cinematic=DecodeCinematicInbound(wire);if(cinematic.status!=Status::Unsupported)return cinematic;
        auto master=master_codec::Decode(wire);if(master.status!=Status::Unsupported)return master;
        auto guild=guild_codec::Decode(wire);if(guild.status!=Status::Unsupported)return guild;
        auto achievement=achievement_codec::Decode(wire);if(achievement.status!=Status::Unsupported)return achievement;
        auto social=social_codec::Decode(wire);if(social.status!=Status::Unsupported)return social;
        auto rank=rank_codec::Decode(wire);if(rank.status!=Status::Unsupported)return rank;
        auto team=team_codec::Decode(wire);if(team.status!=Status::Unsupported)return team;
        auto detail=DecodeRoleDetailInbound(wire);if(detail.status!=Status::Unsupported)return detail;
        auto quest=DecodeQuestInbound(wire);if(quest.status!=Status::Unsupported)return quest;
        auto inventory=DecodeInventoryInbound(wire);if(inventory.status!=Status::Unsupported)return inventory;
        auto route=DecodeRouteInbound(wire);if(route.status!=Status::Unsupported)return route;
        auto dragon=dragon_codec::Inbound(wire);if(dragon.status!=Status::Unsupported)return dragon;
        auto talent=DecodeTalentInbound(wire);if(talent.status!=Status::Unsupported)return talent;
        auto privilege=DecodePrivilegeInbound(wire);if(privilege.status!=Status::Unsupported)return privilege;
        const char* commerceMode=std::getenv("CQYH_WS_COMMERCE_ENABLED");
        auto commerce=(social_codec::MailInbound(id)||(commerceMode&&std::string_view(commerceMode)=="1"))?DecodeCommerceInbound(wire):Result{Status::Unsupported,{}};if(commerce.status!=Status::Unsupported)return commerce;
        auto shop=DecodeShopInbound(wire);if(shop.status!=Status::Unsupported)return shop;
        auto reputation=DecodeReputationInbound(wire);
        if(reputation.status!=Status::Unsupported)return reputation;
        return DecodeUiInbound(wire);
    }
    }
}
std::span<const std::uint8_t> ReferenceMessageSizeTable(){
    // The current launcher consumes this private profile entry. The native
    // client gets its own size table, and 909 is never emitted downstream.
    static const Bytes advertised = []{
        std::array<std::uint8_t,4092> sizes{};
        uLongf length = sizes.size();
        if(uncompress(sizes.data(),&length,kReferenceSizes,sizeof(kReferenceSizes))!=Z_OK || length!=sizes.size())
            return Bytes{};
        const auto entry = CurrentMountProfileRequest * sizeof(std::int32_t);
        if(sizes[entry] || sizes[entry+1] || sizes[entry+2] || sizes[entry+3])return Bytes{};
        sizes[entry] = 2;
        constexpr auto premiumEntry=916u*sizeof(std::int32_t);
        for(unsigned i=0;i<4;++i)if(sizes[premiumEntry+i])return Bytes{};
        sizes[premiumEntry]=20; // Exact current400 body, with its private legacy carrier.

        uLongf compressedLength = compressBound(length);
        Bytes compressed(compressedLength);
        if(compress2(compressed.data(),&compressedLength,sizes.data(),length,Z_DEFAULT_COMPRESSION)!=Z_OK)return Bytes{};
        compressed.resize(compressedLength);
        return compressed;
    }();
    return advertised;
}
bool ValidServerFrame(std::span<const std::uint8_t> p){
    if(p.size()<2||p.size()>65535)return false;
    const auto id=Get16(p);
    if(id==509)return p.size()>=6&&Get16(p,2)==p.size(); // Private current dragon carrier; validated by codec/bridge.
    if(id==916)return p.size()==20; // Dedicated TopGrade preview carrier.
    if(id==905)return p.size()==70; // Owned current ranking identity before client projection.
    if(id==907)return p.size()>=6&&Get16(p,2)==p.size(); // Fully checked by appearance encoder.
    if(id==1002)return p.size()>=90&&Get16(p,2)==p.size();
    struct Table {std::array<std::int32_t,1023> sizes{};bool valid=false;
        Table(){uLongf bytes=sizeof(sizes);valid=uncompress(reinterpret_cast<Bytef*>(sizes.data()),&bytes,kReferenceSizes,sizeof(kReferenceSizes))==Z_OK&&bytes==sizeof(sizes);}};
    static const Table table;
    if(!table.valid||id>=table.sizes.size())return false;
    const auto size=table.sizes[id];
    return size==-1 ? p.size()>=4&&Get16(p,2)==p.size() : size>0&&std::size_t(size)==p.size();
}
Result EncodeLoginAck(std::string_view username,std::span<const std::uint8_t> nativeAck,const LoginAckSettings& cfg) {
    if(nativeAck.size()<sizeof(ExternalMessage::T2C_LOGIN_ACK)||Get16(nativeAck)!=1002||
       Get16(nativeAck,2)!=nativeAck.size()||username.empty()||username.size()>=33||!Utf8(username)||
       !Date(cfg.openingDate)||cfg.openingNode<0)return Bad();
    const auto profile=ReferenceMessageSizeTable();
    if(profile.empty())return Bad();
    Bytes b(90+profile.size(),0);Put(b,0,1002,2);Put(b,2,b.size(),2);
    std::copy(username.begin(),username.end(),b.begin()+4);
    // Password field remains zero: authentication already used a one-use ticket.
    // Shipping checks these login capability bits before weekly/military reminders
    // and menu entry. Both features are disabled by operator request; mask even
    // explicit profiles so a later login cannot re-enable their timed reminders.
    b[69]=cfg.adult;b[70]=cfg.encryptCode;Put(b,71,cfg.clientOptions & ~kDisabledPromotions,4);
    Put(b,75,static_cast<std::uint32_t>(cfg.openingNode),4);
    std::copy(cfg.openingDate.begin(),cfg.openingDate.end(),b.begin()+79);
    std::copy(profile.begin(),profile.end(),b.begin()+90);
    return Good(std::move(b));
}
Result EncodeRoleList(std::span<const ExternalMessage::LOGIN_ROLE_DATA> roles) {
    if(roles.size()>9)return Bad();Bytes b(849,0);Put(b,0,1004,2);b[2]=static_cast<std::uint8_t>(roles.size());
    for(std::size_t i=0;i<roles.size();++i)if(!Role(b,3+i*94,roles[i]))return Bad();
    return Good(std::move(b));
}
Result EncodeCreateRoleAck(const ExternalMessage::LOGIN_ROLE_DATA& role) {
    Bytes b(96,0);Put(b,0,1005,2);if(!Role(b,2,role))return Bad();return Good(std::move(b));
}
Result EncodeSelectRoleAck(std::uint32_t roleId) {
    if(!roleId)return Bad();Bytes b(6,0);Put(b,0,1003,2);Put(b,2,roleId,4);return Good(std::move(b));
}
Result EncodeGameDataBegin(const ExternalMessage::G2C_SYNC_GAME_DATA_BEGIN& d) {
    if(!d.dwRoleID||d.byClass>6||d.bySex<1||d.bySex>2)return Bad();
    Bytes b(176,0);Put(b,0,12,2);Put(b,10,d.dwExp,8);Put(b,18,d.dwMaxExp,8);
    Put(b,34,d.dwRoleID,4);Put(b,38,d.dwSceneTempID,4);Put(b,58,0x7fffffff,4);
    // Both producers expose the remaining bonus-experience pool here. The
    // experience-change packet separately reports the bonus consumed this time.
    Put(b,62,d.dwExtraExp,4);Put(b,70,d.dwPkValue,4);Put(b,90,d.dwServerTime,4);
    Put(b,114,d.wPosX,2);Put(b,116,d.wPosY,2);Put(b,118,d.wPosZ,2);Put(b,120,d.wFaceDirection,2);
    Put(b,124,d.wMaxLevel,2);b[130]=d.byClass;b[131]=d.bySex;b[132]=d.byLevel;
    b[138]=1;b[139]=2;b[140]=d.byPkMode;b[141]=1;
    // Unknown/reserved reference fields remain zero; no native hero/VIP bytes are reinterpreted.
    return Good(std::move(b));
}
Result EncodeEnterScene(const ExternalMessage::G2C_ENTER_SCENE& d,const SceneSettings& cfg) {
    Bytes b(17,0);Put(b,0,39,2);Put(b,2,static_cast<std::uint32_t>(d.nSceneTempID),4);
    Put(b,6,cfg.routeId,4);b[10]=cfg.routeState;
    Put(b,11,d.wX,2);Put(b,13,d.wY,2);Put(b,15,d.wZ,2);return Good(std::move(b));
}
Result EncodeOutbound(std::span<const std::uint8_t> p,std::string_view user,const LoginAckSettings& cfg) {
    if(p.size()<2)return Bad();
    auto dragon=dragon_codec::Outbound(p);if(dragon.status!=Status::Unsupported)return dragon;
    auto appearance=EncodeAppearanceCarrier(p);if(appearance.status!=Status::Unsupported)return appearance;
    auto talent=EncodeTalentOutbound(p);if(talent.status!=Status::Unsupported)return talent;
    auto privilege=EncodePrivilegeOutbound(p);if(privilege.status!=Status::Unsupported)return privilege;
    const char* commerceMode=std::getenv("CQYH_WS_COMMERCE_ENABLED");
    auto master=master_codec::Encode(p);if(master.status!=Status::Unsupported)return master;
    auto guild=guild_codec::Encode(p,InventorySettings{[&cfg](std::span<const std::uint8_t> record,std::size_t& used){return ItemRecord(record,cfg,used);}});if(guild.status!=Status::Unsupported)return guild;
    auto achievement=achievement_codec::Encode(p);if(achievement.status!=Status::Unsupported)return achievement;
    auto social=social_codec::Encode(p,InventorySettings{[&cfg](std::span<const std::uint8_t> record,std::size_t& used){return ItemRecord(record,cfg,used);}});if(social.status!=Status::Unsupported)return social;
    auto commerce=(social_codec::MailOutbound(Get16(p))||(commerceMode&&std::string_view(commerceMode)=="1"))?EncodeCommerceOutbound(p,CommerceSettings{[&cfg](std::span<const std::uint8_t> record,std::size_t& used){return ItemRecord(record,cfg,used);}}):Result{Status::Unsupported,{}};
    if(commerce.status!=Status::Unsupported)return commerce;
    auto rank=rank_codec::Encode(p);if(rank.status!=Status::Unsupported)return rank;
    auto team=team_codec::Encode(p);if(team.status!=Status::Unsupported)return team;
    switch(Get16(p)) {
    case ExternalMessage::g2c_decompose: {
        if(p.size()!=31)return Bad();
        Bytes msg(p.begin(),p.end());
        Put(msg,0,259,2);
        return Good(std::move(msg));
    }
    case ExternalMessage::g2c_role_learn_item_spell:
    case ExternalMessage::g2c_role_remove_item_spell: {
        const bool learn=Get16(p)==ExternalMessage::g2c_role_learn_item_spell;
        if(p.size()!=(learn?6u:5u))return Bad();
        Bytes msg(p.begin(),p.end());
        Put(msg,0,learn?91:92,2);
        return Good(std::move(msg));
    }
    case ExternalMessage::g2c_sync_checkin_info: {
        ExternalMessage::G2C_SYNC_CHECKIN_INFO state{};
        if (!Read(p, state) || state.byLastCheckInIndex > 28 ||
            state.byCanCheckInToday > 1 || state.byCheckInValid > 1) return Bad();
        Bytes b(p.begin(), p.end());
        Put(b, 0, 288, 2);
        return Good(std::move(b));
    }
    case ExternalMessage::g2c_checkin: {
        ExternalMessage::G2C_CHECKIN ack{};
        if (!Read(p, ack) || ack.byIndex == 0 || ack.byIndex > 28) return Bad();
        // The WS success message carries the increment. The following state
        // message carries the authoritative total and whether today was claimed.
        return Good(Bytes{33, 1, 1});
    }
    case ExternalMessage::g2c_sync_title:{
        if(p.size()<6||Get16(p,2)!=p.size()||p.size()!=6u+std::size_t(p[5])*5u)return Bad();
        Bytes b(p.begin(),p.end());bool seen[256]{};
        for(std::size_t at=6;at<p.size();at+=5){
            if(seen[p[at]])return Bad();seen[p[at]]=true;
            const auto seconds=std::uint32_t(p[at+1])|std::uint32_t(p[at+2])<<8|std::uint32_t(p[at+3])<<16|std::uint32_t(p[at+4])<<24;
            Put(b,at+1,cqyh::title_duration::Minutes(seconds),4);
        }
        return Good(std::move(b));
    }
    case ExternalMessage::g2c_add_title:{
        if(p.size()!=7)return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,213,2);const auto seconds=std::uint32_t(p[3])|std::uint32_t(p[4])<<8|std::uint32_t(p[5])<<16|std::uint32_t(p[6])<<24;Put(b,3,cqyh::title_duration::Minutes(seconds),4);return Good(std::move(b));
    }
    case ExternalMessage::g2c_del_title:{
        if(p.size()!=4)return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,214,2);return Good(std::move(b));
    }
    case ExternalMessage::g2c_sync_spell_charges:{
        ExternalMessage::G2C_SYNC_SPELL_CHARGES v{};if(!Read(p,v)||!v.wSpellID||v.dwRechargeMS>0x7fffffff)return Bad();
        // Reference350: skill@2, count@6, next recharge milliseconds@10.
        Bytes b(14,0);Put(b,0,350,2);Put(b,2,v.wSpellID,2);b[6]=v.byCharges;Put(b,10,v.dwRechargeMS,4);
        return Good(std::move(b));
    }
    case ExternalMessage::g2c_sync_attr_change:{
        ExternalMessage::G2C_SYNC_ATTR_CHANGE v{};if(!Read(p,v))return Bad();
        if(!SharedAttribute(v.byAttrID))return {Status::Unsupported,{}};
        Bytes b(7,0);Put(b,0,77,2);b[2]=v.byAttrID;Put(b,3,static_cast<std::uint32_t>(v.nAttrValue),4);
        return Good(std::move(b));
    }
    case ExternalMessage::g2c_sync_hp:{
        ExternalMessage::G2C_SYNC_HP v{};if(!Read(p,v))return Bad();
        Bytes b(14,0);Put(b,0,78,2);Put(b,2,v.dwCharID,4);
        Put(b,6,static_cast<std::uint32_t>(v.nCurrentHp),4);Put(b,10,static_cast<std::uint32_t>(v.nMaxHp),4);
        return Good(std::move(b));
    }
    case ExternalMessage::g2c_sync_mp:{
        ExternalMessage::G2C_SYNC_MP v{};if(!Read(p,v))return Bad();
        Bytes b(6,0);Put(b,0,79,2);Put(b,2,static_cast<std::uint32_t>(v.nCurrentMp),4);
        return Good(std::move(b));
    }
    case ExternalMessage::g2c_sync_role_avatar:{
        ExternalMessage::G2C_SYNC_ROLE_AVATAR v{};if(!Read(p,v))return Bad();
        // Reference138 writes roleId, leaves the container byte6 at0, then equipment slot/id/refine.
        // Native container must actually be equipped; cosmetic/inventory slots need separate adapters.
        // The variable slot update is independent of the three-slot scene snapshot.
        // Couture hats use the actual equipped head slot. Keep other slots excluded.
        if(v.byConSlot!=CONSLOT_EQUIPPED ||
           (v.byItemSlot>=NES_VISIBLE_TOTAL && v.byItemSlot!=NES_HEAD))
            return {Status::Unsupported,{}};
        Bytes b(13,0);Put(b,0,138,2);Put(b,2,v.dwRoleID,4);b[7]=v.byItemSlot;
        Put(b,8,static_cast<std::uint32_t>(v.nTemplateID),4);b[12]=v.byRefineFx;return Good(std::move(b));
    }
    case ExternalMessage::g2c_role_level_up:{
        ExternalMessage::G2C_ROLE_LEVEL_UP v{};if(!Read(p,v)||!v.dwRoleID||!v.byLevel)return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,74,2);return Good(std::move(b));
    }
    case ExternalMessage::g2c_exp_change:{
        ExternalMessage::G2C_EXP_CHANGE v{};if(!Read(p,v))return Bad();
        Bytes b(46,0);Put(b,0,75,2);Put(b,2,static_cast<std::uint32_t>(v.nExpChange),4);
        Put(b,6,static_cast<std::uint32_t>(v.nTodayExp),4);Put(b,10,static_cast<std::uint32_t>(v.nTodayMaxExp),4);
        Put(b,14,static_cast<std::uint32_t>(v.nExtraExp),4);
        Put(b,18,static_cast<std::uint32_t>(v.nExp),8);Put(b,26,static_cast<std::uint32_t>(v.nMaxExp),8);
        // Native has no WS awakening-exp accounting; no awakening rewards/cap are manufactured.
        return Good(std::move(b));
    }
    case ExternalMessage::g2c_extra_exp_change:{
        ExternalMessage::G2C_EXTRA_EXP_CHANGE v{};if(!Read(p,v))return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,76,2);return Good(std::move(b));
    }
    case ExternalMessage::g2c_sync_role_pos:{
        ExternalMessage::G2C_SYNC_ROLE_POS v{};if(!Read(p,v)||!v.dwRoleID)return Bad();
        // Shipping registration 0x140D5284E -> handler 0x140D37200:
        // actor+2, XYZ+6/+8/+10, internal heading+12; advertised length15.
        Bytes b(15,0);Put(b,0,44,2);Put(b,2,v.dwRoleID,4);
        Put(b,6,v.wCurrentX,2);Put(b,8,v.wCurrentY,2);Put(b,10,v.wCurrentZ,2);
        Put(b,12,v.wFaceDirection,2);b[14]=v.byMoveState;return Good(std::move(b));
    }
    case 45:{
        ExternalMessage::G2C_PING_ACK v{};if(!Read(p,v))return Bad();
        // Both implementations echo the received client tick as an unchanged 32-bit bit pattern.
        Bytes b(6,0);Put(b,0,45,2);Put(b,2,v.dwPingTick,4);return Good(std::move(b));
    }
    case 46:{
        ExternalMessage::G2C_CHAR_WALK v{};if(!Read(p,v))return Bad();
        // Both sources send the walk-speed attribute18, not a velocity in cm/s.
        Bytes b(12,0);Put(b,0,46,2);Put(b,2,v.dwCharID,4);Put(b,6,v.wSpeed,2);
        Put(b,8,v.wDestX,2);Put(b,10,v.wDestY,2);return Good(std::move(b));
    }
    case 47:{
        ExternalMessage::G2C_CHAR_RUN v{};if(!Read(p,v))return Bad();
        // Reference field name says duration, but its producer sends run-speed attribute19 unchanged.
        Bytes b(12,0);Put(b,0,47,2);Put(b,2,v.dwCharID,4);Put(b,6,v.wSpeed,2);
        Put(b,8,v.wDestX,2);Put(b,10,v.wDestY,2);return Good(std::move(b));
    }
    case 48:{
        ExternalMessage::G2C_CHAR_STOP v{};if(!Read(p,v))return Bad();
        Bytes b(13,0);Put(b,0,48,2);Put(b,2,v.dwCharID,4);
        // Reference keeps this same-offset byte opaque (UnknownParameter); do not reinterpret it as speed/status.
        b[6]=v.byForce;Put(b,7,v.wCurrentX,2);Put(b,9,v.wCurrentY,2);Put(b,11,v.wCurrentZ,2);
        return Good(std::move(b));
    }
    case ExternalMessage::g2c_char_mine:{
        static_assert(sizeof(ExternalMessage::G2C_CHAR_MINE)==12);
        if(p.size()!=12)return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,59,2);return Good(std::move(b));
    }
    case ExternalMessage::g2c_char_passive_move:{
        ExternalMessage::G2C_CHAR_PASSIVE_MOVE v{};if(!Read(p,v))return Bad();
        Bytes b(17,0);Put(b,0,49,2);Put(b,2,v.dwCharID,4);b[6]=v.byMoveState;
        Put(b,7,v.wDestX,2);Put(b,9,v.wDestY,2);Put(b,11,v.wDestZ,2);
        Put(b,13,v.wFaceDirection,2);Put(b,15,v.wDuration,2);return Good(std::move(b));
    }
    case 50:{
        ExternalMessage::G2C_OBJECT_ROTATE v{};if(!Read(p,v))return Bad();
        // Native scene_object.cpp converts internal frame duration to milliseconds before this message.
        Bytes b(10,0);Put(b,0,50,2);Put(b,2,v.dwCharID,4);Put(b,6,v.wDuration,2);Put(b,8,v.wFaceDirection,2);
        return Good(std::move(b));
    }
    case ExternalMessage::t2c_error_notify:{
        if(p.size()!=14)return Bad();
        // Shipping unlocks the delete button only for its deletion codes.
        // The native guild rejection (277) collides with the WS name DB error.
        // WS also inserts a GMM rejection before Exchange. Map by meaning.
        Bytes b(p.begin(),p.end());
        switch(Get32(p,2)){
        case errLoginCreateRoleNsDbSysErr: Put(b,2,277,4);break;
        case errLoginDeleteRoleNotFound:   Put(b,2,278,4);break;
        case errLoginDeleteRoleDeleted:    Put(b,2,279,4);break;
        case errLoginDeleteRoleMaster:     Put(b,2,280,4);break;
        case errLoginDeleteRoleGuild:      Put(b,2,281,4);break;
        case errLoginDeleteRoleAuction:    Put(b,2,282,4);break;
        case errLoginDeleteRoleExchange:   Put(b,2,284,4);break;
        case errLoginUnDeleteRoleNotFound: Put(b,2,285,4);break;
        default:break;
        }
        return Good(std::move(b));
    }
    case 9:
        if(p.size()!=14)return Bad();
        return Good(Bytes(p.begin(),p.end())); // Proven ID + three little-endian int32 error fields.
    case 1010:{
        ExternalMessage::T2C_PING_ACK v{};if(!Read(p,v))return Bad();
        // WS gateway ping is14B, not the native6B echo. Sending6B makes the
        // client consume8B of the next message and destroys the TCP framing.
        // Shipping0xD39B60 copies heartbeat+6 to the same capability field
        // checked by weekly/military auto-open; preserve all other profile bits.
        Bytes b(14,0);Put(b,0,1010,2);Put(b,2,v.dwPingTick,4);Put(b,6,32367u & ~kDisabledPromotions,4);
        Put(b,10,static_cast<std::uint32_t>(cfg.openingNode),4);return Good(std::move(b));
    }
    case 1009:
        if(p.size()!=sizeof(ExternalMessage::T2C_RETURN_SELECT_ROLE))return Bad();
        return Good(Bytes(p.begin(),p.end())); // Actual native save/logout completion, never an early fake ACK.
    case ExternalMessage::g2c_interact_result:{
        constexpr auto prefix=sizeof(ExternalMessage::G2C_INTERACT_RESULT);
        if(p.size()<=prefix||Get16(p,2)!=p.size())return Bad();
        std::string_view content;
        if(!NativeString(reinterpret_cast<const char*>(p.data()+prefix),p.size()-prefix,content)||content.size()+prefix+1!=p.size())return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,167,2);return Good(std::move(b));
    }
    case 33:
        if(p.size()!=6)return Bad();
        return Good(Bytes(p.begin(),p.end())); // Sync-end role ID.
    case 14:{
        if(p.size()<4||Get16(p,2)!=p.size()||(p.size()-4)%sizeof(ExternalMessage::ATTR_DATA)!=0)return Bad();
        Bytes b(6+201*7,0);Put(b,0,14,2);Put(b,2,b.size(),2);
        for(unsigned i=0;i<=200;++i)b[6+i*7]=static_cast<std::uint8_t>(i);
        bool seen[201]{};
        for(std::size_t off=4;off<p.size();off+=sizeof(ExternalMessage::ATTR_DATA)){
            ExternalMessage::ATTR_DATA attr{};std::memcpy(&attr,p.data()+off,sizeof(attr));
            if(attr.byAttrID>200||seen[attr.byAttrID])return Bad();seen[attr.byAttrID]=true;
            if(SharedAttribute(attr.byAttrID))Put(b,7+attr.byAttrID*7,static_cast<std::uint32_t>(attr.nAttrValue),4);
        }
        // Reference SorcererBasics sends both the complete table and per-attribute
        // changes: some Shipping HUD listeners consume only message77. Preserve
        // that ordering, and only send deltas for actual shared native records.
        Result batch{Status::Ok,{}};batch.packets.push_back(std::move(b));
        for(std::size_t off=4;off<p.size();off+=sizeof(ExternalMessage::ATTR_DATA)){
            ExternalMessage::ATTR_DATA attr{};std::memcpy(&attr,p.data()+off,sizeof(attr));
            if(!SharedAttribute(attr.byAttrID))continue;
            Bytes delta(7,0);Put(delta,0,77,2);delta[2]=attr.byAttrID;
            Put(delta,3,static_cast<std::uint32_t>(attr.nAttrValue),4);batch.packets.push_back(std::move(delta));
        }
        // bytes must remain empty: the transport appends it after packets.
        return batch;
    }
    case 15:{
        ExternalMessage::G2C_SYNC_CONTAINER_SIZES v{};if(!Read(p,v))return Bad();
        Bytes b(11,0);Put(b,0,15,2);b[2]=std::max<std::uint8_t>(16,v.abySizes[CONSLOT_EQUIPPED]);
        b[3]=v.abySizes[CONSLOT_DEFAULT];b[4]=v.abySizes[CONSLOT_BANK];b[9]=v.abySizes[CONSLOT_RESOURCE];
        return Good(std::move(b));
    }
    case 17:return Items(p,cfg,false);
    case 35:return Items(p,cfg,true);
    case 60:{ExternalMessage::G2C_CHAR_APPEAR v{};if(!Read(p,v))return Bad();return Appear(v.stAppearData,v.byAppearType);}
    case 61:{
        if(p.size()<4||Get16(p,2)!=p.size()||(p.size()-4)%sizeof(ExternalMessage::CHAR_APPEAR_DATA)!=0)return Bad();
        Result batch{Status::Ok,{}};
        for(std::size_t off=4;off<p.size();off+=sizeof(ExternalMessage::CHAR_APPEAR_DATA)){
            ExternalMessage::CHAR_APPEAR_DATA d{};std::memcpy(&d,p.data()+off,sizeof(d));auto one=Appear(d,1);
            if(one.status!=Status::Ok)return one;batch.packets.push_back(std::move(one.bytes));
        }
        return batch;
    }
    case 62:{ExternalMessage::G2C_OBJECT_DISAPPEAR v{};if(!Read(p,v))return Bad();return Good(Bytes(p.begin(),p.end()));}
    case 64:{ExternalMessage::G2C_SYNC_ROLE_DATA v{};if(!Read(p,v))return Bad();return PlayerAppearance(v);}
    case 65:{
        ExternalMessage::G2C_SYNC_NPC_DATA v{};if(!Read(p,v))return Bad();
        if(v.nTemplateID<0||v.nTemplateID>65535)return {Status::Unsupported,{}};
        Bytes b(16,0);Put(b,0,65,2);Put(b,2,v.dwNpcID,4);Put(b,6,static_cast<std::uint32_t>(v.nTemplateID),2);
        b[10]=v.byQuality;b[11]=v.byLevel;Put(b,12,static_cast<std::uint32_t>(v.nMaxHp),4);return Good(std::move(b));
    }
    case 66:{
        ExternalMessage::G2C_SYNC_NPC_EX_DATA v{};if(!Read(p,v))return Bad();
        if(v.nTemplateID<0||v.nTemplateID>65535)return {Status::Unsupported,{}};
        std::string_view name;if(!NativeString(v.szHostName,sizeof(v.szHostName),name))return Bad();
        // Hosted NPCs use the client's extended58-byte record, not normal65.
        Bytes b(58,0);Put(b,0,66,2);Put(b,2,v.dwNpcID,4);Put(b,6,static_cast<std::uint32_t>(v.nTemplateID),2);
        b[10]=v.byQuality;b[11]=v.byLevel;Put(b,12,static_cast<std::uint32_t>(v.nMaxHp),4);
        b[16]=v.byType;b[17]=v.byPetLevel;Put(b,18,v.dwHostID,4);
        std::copy(name.begin(),name.end(),b.begin()+22);return Good(std::move(b));
    }
    case ExternalMessage::g2c_sync_hero_data:{
        ExternalMessage::G2C_SYNC_HERO_DATA v{};
        static_assert(sizeof(v)==79);
        std::string_view name,owner;
        if(!Read(p,v)||(v.dwHeroID>>28)!=2||v.byClass>6||v.bySex<1||v.bySex>2||!v.byLevel||
           v.nMaxHp<=0||v.nMaxMp<0||!NativeString(v.szName,sizeof(v.szName),name)||name.empty()||
           !NativeString(v.szMasterName,sizeof(v.szMasterName),owner)||owner.empty())return Bad();
        Bytes b(93,0);
        Put(b,0,67,2);Put(b,2,v.dwHeroID,4);
        std::copy(name.begin(),name.end(),b.begin()+6);
        std::copy(owner.begin(),owner.end(),b.begin()+38);
        b[70]=v.byClass;b[71]=v.bySex;b[72]=v.byLevel;
        for(unsigned i=0;i<3;++i)Put(b,73+i*4,static_cast<std::uint32_t>(v.anAvatar[i]),4);
        Put(b,85,static_cast<std::uint32_t>(v.nMaxHp),4);
        Put(b,89,static_cast<std::uint32_t>(v.nMaxMp),4);
        return Good(std::move(b));
    }
    case 18:{
        if(p.size()<4||Get16(p,2)!=p.size()||(p.size()-4)%sizeof(ExternalMessage::SPELL_DATA)!=0)return Bad();
        const auto count=(p.size()-4)/sizeof(ExternalMessage::SPELL_DATA);Bytes b(12+count*6,0);
        if(b.size()>65535)return Bad();Put(b,0,18,2);Put(b,2,b.size(),2);Put(b,8,count,4);
        for(std::size_t i=0;i<count;++i){
            ExternalMessage::SPELL_DATA spell{};std::memcpy(&spell,p.data()+4+i*sizeof(spell),sizeof(spell));
            Put(b,12+i*6,spell.wID,2);Put(b,14+i*6,spell.wCurPts,2);b[16+i*6]=spell.byRuneSlot;b[17+i*6]=spell.bySpellLevel;
        }
        return Good(std::move(b));
    }
    case 19:{
        ExternalMessage::G2C_SYNC_SPELL_SLOT v{};if(!Read(p,v))return Bad();
        Bytes b(132,0);Put(b,0,19,2);Put(b,2,b.size(),2);for(unsigned i=0;i<32;++i)b[4+i*4]=static_cast<std::uint8_t>(i);
        bool seen[32]{};for(const auto& slot:v.astSlot){
            if(slot.bySlotID>=32||slot.byLocked>1||seen[slot.bySlotID])return Bad();seen[slot.bySlotID]=true;
            std::optional<std::uint8_t> target;
            if(slot.bySlotID==qssNormalAtk)target=0;
            else target=UiActiveSlotToWs(slot.bySlotID);
            // WS4..7 are specific passive buttons, not native passive indices2..4.
            // No unknown passive/QTE meaning is fabricated by a same-index copy.
            if(!target)continue;
            Put(b,5+*target*4,slot.wSpellID,2);b[7+*target*4]=slot.byLocked;
        }
        return Good(std::move(b));
    }
    case 1002:{
        auto login=EncodeLoginAck(user,p,cfg);if(login.status!=Status::Ok)return login;
        Result batch{Status::Ok,{}};
        batch.packets.push_back(std::move(login.bytes));
        // Reference account-login order: login ACK first, then service-state0.
        // The transport encrypts each packet independently; ID1002 remains plaintext.
        Bytes state(3,0);Put(state,0,1012,2);batch.packets.push_back(std::move(state));
        return batch;
    }
    case 1003:{ExternalMessage::T2C_SELECT_ROLE_ACK v{};if(!Read(p,v))return Bad();return EncodeSelectRoleAck(v.dwRoleID);}
    case 1004:{ExternalMessage::T2C_SYNC_ROLE_LIST v{};if(!Read(p,v)||v.byCount>MAX_ROLE_PER_USER)return Bad();return EncodeRoleList(std::span(v.RoleData).first(v.byCount));}
    case 1005:{ExternalMessage::T2C_CREATE_ROLE_ACK v{};if(!Read(p,v))return Bad();return EncodeCreateRoleAck(v.RoleData);}
    case 12:{ExternalMessage::G2C_SYNC_GAME_DATA_BEGIN v{};if(!Read(p,v))return Bad();return EncodeGameDataBegin(v);}
    case 38:{
        ExternalMessage::G2C_SYNC_FRAME v{};if(!Read(p,v))return Bad();
        Bytes b(6,0);Put(b,0,38,2);Put(b,2,static_cast<std::uint32_t>(v.nFrame),4);
        return Good(std::move(b));
    }
    case 39:{
        if(!cfg.sceneRouteId||!cfg.sceneState)return {Status::Unsupported,{}};
        ExternalMessage::G2C_ENTER_SCENE v{};if(!Read(p,v))return Bad();
        return EncodeEnterScene(v,SceneSettings{*cfg.sceneRouteId,*cfg.sceneState});
    }
    case 40:{
        ExternalMessage::G2C_LEAVE_SCENE v{};if(!Read(p,v))return Bad();
        return Good(std::vector<std::uint8_t>{40,0});
    }
    case 41:{
        ExternalMessage::G2C_CHANGESCENE_ENTER v{};if(!Read(p,v))return Bad();
        if(v.byIsInJump>1)return Bad();
        //41 STARTS map loading;39 is the final enter after the client's load
        // acknowledgement. Replacing41 with39 skips the real client loader.
        // Reference41 reserves bytes2..5; native does not initialize its GS ID.
        Bytes b(23,0);Put(b,0,41,2);Put(b,6,static_cast<std::uint32_t>(v.nSceneTempID),4);
        Put(b,10,static_cast<std::uint32_t>(v.nSceneID),4);Put(b,14,v.wDestX,2);
        Put(b,16,v.wDestY,2);Put(b,18,v.wDestZ,2);Put(b,20,v.wFaceDirection,2);b[22]=v.byIsInJump;
        return Good(std::move(b));
    }
    case ExternalMessage::g2c_chat_message:case ExternalMessage::m2c_chat_message:
        return EncodeChatOutbound(p,ChatSettings{cfg.roleLevel});
    default:{
        if(cfg.mountState){auto mount=EncodeMountOutbound(p,*cfg.mountState);if(mount.status!=Status::Unsupported)return mount;}
        auto lifecycle=EncodeRoleLifecycleOutbound(p);if(lifecycle.status!=Status::Unsupported)return lifecycle;
        auto drop=EncodeDropOutbound(p,DropSettings{[&cfg](std::span<const std::uint8_t> record,std::size_t& used){return ItemRecord(record,cfg,used);}});if(drop.status!=Status::Unsupported)return drop;
        auto doodad=EncodeDoodadOutbound(p);if(doodad.status!=Status::Unsupported)return doodad;
        auto cinematic=EncodeCinematicOutbound(p);if(cinematic.status!=Status::Unsupported)return cinematic;
        auto combat=EncodeCombatOutbound(p);if(combat.status!=Status::Unsupported)return combat;
        auto route=EncodeRouteOutbound(p);if(route.status!=Status::Unsupported)return route;
        auto shop=EncodeShopOutbound(p,ShopSettings{cfg.boundOnPurchase});if(shop.status!=Status::Unsupported)return shop;
        auto inventory=EncodeInventoryOutbound(p,InventorySettings{[&cfg](std::span<const std::uint8_t> record,std::size_t& used){return ItemRecord(record,cfg,used);},cfg.refinement});if(inventory.status!=Status::Unsupported)return inventory;
        auto money=EncodeMoneyOutbound(p);if(money.status!=Status::Unsupported)return money;
        auto detail=EncodeRoleDetailOutbound(p);if(detail.status!=Status::Unsupported)return detail;
        auto quest=EncodeQuestOutbound(p);if(quest.status!=Status::Unsupported)return quest;
        auto reputation=EncodeReputationOutbound(p);if(reputation.status!=Status::Unsupported)return reputation;
        return EncodeUiOutbound(p);
    }
    }
}
Result EncodeOutbound(std::span<const std::uint8_t> p,std::string_view user) {return EncodeOutbound(p,user,LoginAckSettings{});}
} // namespace cqyh::ws
