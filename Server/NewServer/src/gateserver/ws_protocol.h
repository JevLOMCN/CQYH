#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>
namespace ExternalMessage { struct LOGIN_ROLE_DATA; struct G2C_SYNC_GAME_DATA_BEGIN; struct G2C_ENTER_SCENE; }
namespace cqyh::ws {
enum class Status { Ok, Unsupported, Malformed };
struct Result { Status status = Status::Malformed; std::vector<std::uint8_t> bytes; std::vector<std::vector<std::uint8_t>> packets; };
struct MountState;
struct RuneRefinementState;
struct LoginAckSettings {
    MountState* mountState = nullptr;
    RuneRefinementState* refinement = nullptr;
    std::int32_t openingNode = 0;
    std::function<bool(std::uint32_t)> isEquipmentTemplate;
    std::function<std::optional<std::int32_t>(std::uint32_t)> roleLevel;
    std::function<std::optional<bool>(std::uint32_t)> boundOnPurchase;
    std::string_view openingDate; // Required yyyy-MM-dd; no invented deployment date.
    std::optional<std::uint32_t> sceneRouteId;
    std::optional<std::uint8_t> sceneState;
    std::uint8_t adult = 1;
    std::uint8_t encryptCode = 129;
    std::uint32_t clientOptions = 0x5e6e; // Observed reference profile, not native flags.
};
// Length includes the message ID. Unknown IDs are not implicitly supported.
std::optional<std::uint16_t> ClientPacketSize(std::uint16_t id);
Result DecodeCreateRole(std::span<const std::uint8_t> wire);
Result DecodeInbound(std::span<const std::uint8_t> wire);
Result EncodeStatus(std::uint8_t state, std::uint32_t activeSessions);
std::span<const std::uint8_t> ReferenceMessageSizeTable();
bool ValidServerFrame(std::span<const std::uint8_t> packet);
Result EncodeLoginAck(std::string_view username, std::span<const std::uint8_t> nativeAck, const LoginAckSettings& settings);
Result EncodeRoleList(std::span<const ExternalMessage::LOGIN_ROLE_DATA> roles);
Result EncodeCreateRoleAck(const ExternalMessage::LOGIN_ROLE_DATA& role);
Result EncodeSelectRoleAck(std::uint32_t roleId);
Result EncodeGameDataBegin(const ExternalMessage::G2C_SYNC_GAME_DATA_BEGIN& data);
struct SceneSettings { std::uint32_t routeId; std::uint8_t routeState; };
Result EncodeEnterScene(const ExternalMessage::G2C_ENTER_SCENE& data, const SceneSettings& settings);
Result EncodeOutbound(std::span<const std::uint8_t> nativePacket, std::string_view username, const LoginAckSettings& settings);
// The overload without deployment settings rejects a login ACK rather than guessing its layout/date.
Result EncodeOutbound(std::span<const std::uint8_t> nativePacket, std::string_view username);
} // namespace cqyh::ws
