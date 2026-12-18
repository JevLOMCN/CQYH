#pragma once

#include "ws_protocol.h"
#include "achievement_def.h"
#include "c2g_message.h"
#include "g2c_message.h"

namespace cqyh::ws::achievement_codec {

inline unsigned Read(std::span<const std::uint8_t> packet, std::size_t offset, unsigned size)
{
    unsigned value = 0;
    for (unsigned i = 0; i < size; ++i)
        value |= unsigned(packet[offset + i]) << (8 * i);
    return value;
}

inline Result Remap(std::span<const std::uint8_t> packet, unsigned id)
{
    std::vector<std::uint8_t> bytes(packet.begin(), packet.end());
    bytes[0] = static_cast<std::uint8_t>(id);
    bytes[1] = static_cast<std::uint8_t>(id >> 8);
    return {Status::Ok, std::move(bytes)};
}

inline bool IsAchievement(unsigned id)
{
    return id > 0 && id < ACHIEVEMENT_MAX;
}

inline Result Decode(std::span<const std::uint8_t> packet)
{
    const auto id = Read(packet, 0, 2);
    if (id != 155 && id != 157)
        return {Status::Unsupported, {}};
    if (packet.size() != 6 || !IsAchievement(Read(packet, 2, 4)))
        return {Status::Malformed, {}};
    return Remap(packet, id == 155 ? ExternalMessage::c2g_complete_achievement : ExternalMessage::c2g_reward_achievement);
}

inline Result Encode(std::span<const std::uint8_t> packet)
{
    using namespace ExternalMessage;
    switch (Read(packet, 0, 2)) {
    case g2c_sync_achievement_list:
        // Count (4), 512 completion dates, claim bits, 128 counters, reset dates,
        // and 24 handbook bitsets. The comparison blob uses this same format.
        if (packet.size() == 2388 && Read(packet, 2, 2) == packet.size() &&
            Read(packet, 4, 4) < ACHIEVEMENT_MAX && Read(packet, 4, 4) == Read(packet, 8, 4))
            return Remap(packet, 29);
        break;
    case g2c_complete_achievement:
        if (packet.size() == sizeof(G2C_COMPLETE_ACHIEVEMENT) &&
            IsAchievement(Read(packet, 2, 4)) && Read(packet, 6, 4) > 0 && Read(packet, 6, 4) <= 65535)
            return Remap(packet, 218);
        break;
    case g2c_reward_achievement:
        if (packet.size() == sizeof(G2C_REWARD_ACHIEVEMENT) && IsAchievement(Read(packet, 2, 4)))
            return Remap(packet, 220);
        break;
    case g2c_update_achievement_variable:
        if (packet.size() == sizeof(G2C_UPDATE_ACHIEVEMENT_VARIABLE) &&
            Read(packet, 2, 4) < MAX_ACHIEVEMENT_STATISTIC_COUNT)
            return Remap(packet, 221);
        break;
    case g2c_activate_hankbook:
        if (packet.size() == sizeof(G2C_ACTIVATE_HANKBOOK) && Read(packet, 2, 4) > htInvalid &&
            Read(packet, 2, 4) < htTotal && Read(packet, 6, 4) < MAX_HANKBOOK_COUNT_PER_TYPE)
            return Remap(packet, 222);
        break;
    default:
        return {Status::Unsupported, {}};
    }
    return {Status::Malformed, {}};
}

}
