#include "ws_role_lifecycle_protocol.h"
namespace cqyh::ws {
namespace {
unsigned U16(std::span<const std::uint8_t> p) {
    return unsigned(p[0]) | (unsigned(p[1]) << 8);
}
Result RoleOperation(std::span<const std::uint8_t> p) {
    if(p.size()!=6 || !(p[2]|p[3]|p[4]|p[5]))return {Status::Malformed,{}};
    return {Status::Ok,{p.begin(),p.end()}};
}
}
Result DecodeRoleLifecycleInbound(std::span<const std::uint8_t> p) {
    if(p.size()<2)return {Status::Malformed,{}};
    switch(U16(p)) {
    case 1003: // WS/native soft-delete: uint32 owned role ID.
    case 1004: // WS/native permanent delete of an already deleted role.
    case 1005: // WS/native restore.
        // Current Shipping Send_DeleteRole (RVA D703F0) writes 0x3EB and
        // the selected role ID at +2, then sends exactly 6 bytes. Its UI
        // confirmation/captcha is local; no verification text is in this body.
        // GT retains selection-state, ownership and deletion-state checks;
        // DB retains the actual persistent operation. Never fabricate an ACK.
        return RoleOperation(p);
    default:return {Status::Unsupported,{}};
    }
}
Result EncodeRoleLifecycleOutbound(std::span<const std::uint8_t> p) {
    if(p.size()<2)return {Status::Malformed,{}};
    switch(U16(p)) {
    case 1006: // delete ACK, emitted only after DB success
    case 1007: // restore ACK
    case 1008: // permanent-delete ACK
        return RoleOperation(p);
    default:return {Status::Unsupported,{}};
    }
}
}
