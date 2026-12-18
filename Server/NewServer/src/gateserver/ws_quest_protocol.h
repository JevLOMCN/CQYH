#pragma once
#include "ws_protocol.h"
#include "ws_quest_catalog.h"
namespace cqyh::ws {
Result DecodeQuestInbound(std::span<const std::uint8_t> wire);
void SetQuestRoleProgressCatalog(const QuestRoleIndices& progress, bool snowReputation);
Result EncodeQuestOutbound(std::span<const std::uint8_t> nativePacket);
}
