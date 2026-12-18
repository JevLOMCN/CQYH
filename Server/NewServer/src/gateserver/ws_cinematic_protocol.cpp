#include "ws_cinematic_protocol.h"
#include <array>
#include <algorithm>

namespace cqyh::ws {
namespace {
std::uint16_t U16(std::span<const std::uint8_t> p, std::size_t offset=0) {
    return std::uint16_t(p[offset]) | (std::uint16_t(p[offset+1]) << 8);
}
Result Bad() { return {Status::Malformed,{}}; }
Result No() { return {Status::Unsupported,{}}; }
}
bool IsWsCinematicRoleVariable(std::uint16_t index) {
    // Static evidence: current WS 27 *Cinematic*.udk VarChange_Role events,
    // linked SeqVar_Int values, native quest/main.lua, and reference producer
    // 玩家实例.cs 完成任务激活11111111. These indices identify authored map
    // events, not the reference profile's membership/menu role variables.
    constexpr std::array<std::uint16_t,24> indices{
        122,123,124,125,126,127,128,132,133,134,135,140,
        161,162,163,164,165,166,169,170,173,174,175,176};
    return std::find(indices.begin(),indices.end(),index)!=indices.end();
}
Result DecodeCinematicInbound(std::span<const std::uint8_t> p) {
    if(p.size()<2)return Bad();
    if(U16(p)!=25)return No();
    if(p.size()!=2)return Bad();
    // WS 跳过剧情动画 and native C2G_CANCEL_CUTSCENE are both ID25/2B.
    // Native OnCancelCutScene owns the actual state/control-count transition.
    return {Status::Ok,{p.begin(),p.end()}};
}
Result EncodeCinematicOutbound(std::span<const std::uint8_t> p) {
    if(p.size()<2)return Bad();
    if(U16(p)==180) {
        // Native G2C_SYNC_SCENE_VARIABLES -> WS 同步场景变量184.
        // Scene Kismet indices are map-local (native MAX_SCENE_VARIABLE_COUNT32),
        // unlike the incompatible persistent role-variable/UI namespaces.
        if(p.size()<4 || p.size()>4+32*6 || U16(p,2)!=p.size() || (p.size()-4)%6)return Bad();
        std::array<bool,32> seen{};
        for(std::size_t i=4;i<p.size();i+=6) {
            const auto index=U16(p,i);
            if(index>=seen.size() || seen[index])return Bad();
            seen[index]=true;
        }
        std::vector<std::uint8_t> out(p.begin(),p.end());out[0]=184;out[1]=0;
        return {Status::Ok,std::move(out)};
    }
    if(U16(p)!=183)return No();
    // Packed native G2C_UPDATE_VARIABLE and WS 同步补充变量 share:
    // byte namespace, ushort index, int32 reference object, int32 value.
    if(p.size()!=13)return Bad();
    const auto index=U16(p,3);
    if(!((p[2]==1 && IsWsCinematicRoleVariable(index)) || (p[2]==2 && index<32)))return No();
    std::vector<std::uint8_t> out(p.begin(),p.end());
    out[0]=187;out[1]=0;
    // Preserve the server's reference ID and signed value. The client quest
    // manager dispatches role Kismet events without comparing reference IDs.
    // In particular, never synthesize completion bits or change cutscene time.
    return {Status::Ok,std::move(out)};
}
}
