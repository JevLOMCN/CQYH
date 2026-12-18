#include "ws_teleport_protocol.h"
#include "ws_teleport_limits.h"
#include <charconv>
namespace cqyh::ws {
namespace {
bool Hash(std::string_view s){if(s.size()!=64)return false;for(char c:s)if(!((c>='0'&&c<='9')||(c>='A'&&c<='F')))return false;return true;}
bool Number(std::string_view s,std::uint32_t& n){if(s.empty()||s[0]=='0')return false;auto r=std::from_chars(s.data(),s.data()+s.size(),n);return r.ec==std::errc{}&&r.ptr==s.data()+s.size()&&n>0&&n<=0x7fffffffu;}
}
std::optional<std::uint32_t> TeleportLinkMap::Find(std::uint32_t scene,std::uint32_t link)const{
    auto it=links.find({scene,link});return it==links.end()?std::nullopt:std::optional(it->second);
}
std::optional<TeleportLinkMap> ParseTeleportLinkMap(std::string_view text,std::string_view expectedGlobal,std::string_view expectedNative){
    if(text.size()>1024*1024||!Hash(expectedGlobal)||!Hash(expectedNative))return std::nullopt;
    TeleportLinkMap result;unsigned lineNo=0;
    while(!text.empty()){
        auto end=text.find('\n');auto line=text.substr(0,end);text=end==text.npos?std::string_view{}:text.substr(end+1);
        if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        if(++lineNo==1){if(line!="# WS_TELEPORT_LINK_MAP_V1")return std::nullopt;continue;}
        constexpr std::string_view global="# GlobalMapsInfosSha256=",native="# TeleportsSha256=";
        if(line.starts_with(global)){if(!result.globalMapSha256.empty())return std::nullopt;result.globalMapSha256=line.substr(global.size());continue;}
        if(line.starts_with(native)){if(!result.teleportsSha256.empty())return std::nullopt;result.teleportsSha256=line.substr(native.size());continue;}
        if(line.empty()||line[0]=='#')continue;
        auto a=line.find('\t'),b=a==line.npos?line.npos:line.find('\t',a+1);
        if(a==line.npos||b==line.npos||line.find('\t',b+1)!=line.npos)return std::nullopt;
        std::uint32_t scene{},link{},orig{};
        if(!Number(line.substr(0,a),scene)||!Number(line.substr(a+1,b-a-1),link)||!Number(line.substr(b+1),orig)
            ||orig>=cqyh::teleport::kNativePointLimit||result.links.size()>=20000||!result.links.emplace(std::make_pair(scene,link),orig).second)return std::nullopt;
    }
    if(result.globalMapSha256!=expectedGlobal||result.teleportsSha256!=expectedNative||result.links.empty())return std::nullopt;
    return result;
}
Result DecodeTeleportInbound(std::span<const std::uint8_t> wire,std::uint32_t scene,const TeleportResolver& resolve){
    if(wire.size()<2)return {Status::Malformed,{}};
    const auto id=std::uint16_t(wire[0])|(std::uint16_t(wire[1])<<8);
    if(id!=22)return {Status::Unsupported,{}};
    if(wire.size()!=6)return {Status::Malformed,{}};
    const auto link=std::uint32_t(wire[2])|(std::uint32_t(wire[3])<<8)|(std::uint32_t(wire[4])<<16)|(std::uint32_t(wire[5])<<24);
    if(!link||link>0x7fffffffu)return {Status::Malformed,{}};
    if(!scene||!resolve)return {Status::Unsupported,{}};
    const auto orig=resolve(scene,link);if(!orig||!*orig||*orig>=cqyh::teleport::kNativePointLimit)return {Status::Unsupported,{}};
    std::vector<std::uint8_t> b(wire.begin(),wire.end());for(unsigned i=0;i<4;++i)b[2+i]=static_cast<std::uint8_t>(*orig>>(i*8));
    return {Status::Ok,std::move(b)};
}
}
