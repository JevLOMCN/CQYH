#pragma once
#include "ws_protocol.h"
#include <map>
#include <string>
namespace cqyh::ws {
using TeleportResolver=std::function<std::optional<std::uint32_t>(std::uint32_t scene,std::uint32_t clientLink)>;
struct TeleportLinkMap {
    std::string globalMapSha256,teleportsSha256;
    std::map<std::pair<std::uint32_t,std::uint32_t>,std::uint32_t> links;
    std::optional<std::uint32_t> Find(std::uint32_t scene,std::uint32_t link)const;
};
// Strict generated TSV with provenance. Expected hashes bind the sidefile to
// the selected client GlobalMapsInfos and the actual native teleports.bin.
std::optional<TeleportLinkMap> ParseTeleportLinkMap(std::string_view text,
    std::string_view expectedGlobalMapSha256,std::string_view expectedTeleportsSha256);
// Only WS profile calls this. Native22 remains untouched. No nearest-portal,
// coordinate rewrite, guessed same-number ID or distance-check relaxation.
Result DecodeTeleportInbound(std::span<const std::uint8_t> wire,std::uint32_t currentScene,const TeleportResolver& resolve);
}
