#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_set>
#include <optional>
#include <unordered_map>
#include "ws_teleport_protocol.h"
namespace cqyh::ws {
struct Configuration {
    bool enabled = false;
    std::string address = "127.0.0.1";
    unsigned port = 18701, area = 1, group = 1, backendPort = 8012;
    std::string backendKey, openingDate = "2026-11-27";
    int openingNode = 1;
    std::unordered_set<std::uint32_t> equipmentIds;
    std::unordered_map<std::uint32_t,std::uint8_t> itemBindTypes;
    TeleportLinkMap teleportLinks;
    std::unordered_set<std::uint32_t> questIds; // Actual loaded native table; no stale static allowlist.
};
const Configuration& Config();
void LoadConfiguration();
struct Authentication { std::uint32_t session; bool accepted; std::string user; };
bool BeginAuthentication(std::uint32_t session, const std::string& ticket);
std::vector<Authentication> PollAuthentication();
struct MountState;
struct RuneRefinementState;
MountState* PlayerMountState(std::uint32_t session);
RuneRefinementState* PlayerRefinementState(std::uint32_t session);
void ObservePlayer(std::uint32_t session,std::uint32_t role,std::uint8_t level);
void ObservePlayerLevel(std::uint32_t role,std::uint8_t level);
void ObservePlayerScene(std::uint32_t session,std::uint32_t scene);
std::optional<std::uint32_t> PlayerScene(std::uint32_t session);
void ForgetPlayer(std::uint32_t session);
void EnableCurrentMountProfile(std::uint32_t session);
void ForgetConnection(std::uint32_t session);
std::optional<std::int32_t> PlayerLevel(std::uint32_t role);
}
