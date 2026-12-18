#include "stdafx.h"
#include "ws_connection.h"
#include "ws_quest_protocol.h"
#include "ws_player_context.h"
#ifdef WIN32
#include <winhttp.h>
#endif
#include <future>
#include <chrono>
#include <memory>
#include <algorithm>
#include <fstream>
namespace cqyh::ws {
namespace {
Configuration config;
PlayerContext players;
std::unordered_set<std::uint32_t> currentMountProfiles;
struct Pending { std::uint32_t session; std::future<Authentication> result; };
std::vector<Pending> pending;
#ifdef WIN32
struct CloseHttp { void operator()(void* p) const { if(p) WinHttpCloseHandle(p); } };
using Http = std::unique_ptr<void, CloseHttp>;
Authentication Consume(std::uint32_t session, std::string ticket) {
    Authentication result{session, false, {}};
    Http http(WinHttpOpen(L"CQYH-WS/1", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0));
    if(!http) return result;
    WinHttpSetTimeouts(http.get(), 500, 500, 1500, 2000);
    Http connection(WinHttpConnect(http.get(), L"127.0.0.1", static_cast<INTERNET_PORT>(config.backendPort), 0));
    if(!connection) return result;
    Http request(WinHttpOpenRequest(connection.get(), L"POST", L"/ws/consume", nullptr, nullptr, nullptr, 0));
    if(!request) return result;
    DWORD options = WINHTTP_DISABLE_REDIRECTS;
    WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &options, sizeof(options));
    std::string fields = "area=" + std::to_string(config.area) + "&group=" + std::to_string(config.group)
        + "&session=ws-" + std::to_string(session) + "&ticket=" + ticket;
    std::string headers = "Content-Type: application/x-www-form-urlencoded\r\nX-Backend-Key: " + config.backendKey + "\r\n";
    std::wstring wide(headers.begin(), headers.end());
    if(!WinHttpSendRequest(request.get(), wide.c_str(), static_cast<DWORD>(wide.size()), fields.data(),
        static_cast<DWORD>(fields.size()), static_cast<DWORD>(fields.size()), 0) || !WinHttpReceiveResponse(request.get(), nullptr)) return result;
    DWORD status = 0, size = sizeof(status);
    if(!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        nullptr, &status, &size, nullptr) || status != 200) return result;
    std::string reply; char buffer[128]; DWORD read = 0;
    do {
        if(!WinHttpReadData(request.get(), buffer, sizeof(buffer), &read)) return result;
        reply.append(buffer, read); if(reply.size() > 36) return result;
    } while(read);
    if(reply.rfind("OK\t", 0) != 0 || reply.size() < 4 || reply.size() > 35) return result;
    auto user = reply.substr(3);
    if(user.find_first_of("\r\n\t&") != std::string::npos || user.find('\0') != std::string::npos) return result;
    result.user = std::move(user); result.accepted = true; return result;
}
#else
Authentication Consume(std::uint32_t session, std::string) { return {session,false,{}}; }
#endif
}
const Configuration& Config() { return config; }
MountState* PlayerMountState(std::uint32_t session){return players.Mounts(session);}
RuneRefinementState* PlayerRefinementState(std::uint32_t session){return players.Refinement(session);}
void ObservePlayer(std::uint32_t session,std::uint32_t role,std::uint8_t level){
    players.Observe(session,role,level);
    if(auto* state=players.Mounts(session))state->sixSoulSlots=currentMountProfiles.contains(session);
}
void ObservePlayerLevel(std::uint32_t role,std::uint8_t level){players.LevelUp(role,level);}
void ObservePlayerScene(std::uint32_t session,std::uint32_t scene){players.EnterScene(session,scene);}
std::optional<std::uint32_t> PlayerScene(std::uint32_t session){return players.Scene(session);}
void ForgetPlayer(std::uint32_t session){players.Forget(session);}
void EnableCurrentMountProfile(std::uint32_t session){currentMountProfiles.insert(session);}
void ForgetConnection(std::uint32_t session){
    currentMountProfiles.erase(session);
    players.Forget(session);
}
std::optional<std::int32_t> PlayerLevel(std::uint32_t role){return players.Level(role);}
void LoadConfiguration() {
    config = {};
#ifdef WIN32
    char value[1024]{};
    config.enabled = GetPrivateProfileIntA("WS", "Enabled", 0, ".\\ws-compat.ini") != 0;
    if(!config.enabled) return;
    GetPrivateProfileStringA("WS", "ListenAddress", "127.0.0.1", value, sizeof(value), ".\\ws-compat.ini"); config.address = value;
    config.port = GetPrivateProfileIntA("WS", "ListenPort", 18701, ".\\ws-compat.ini");
    config.area = GetPrivateProfileIntA("WS", "Area", 1, ".\\ws-compat.ini");
    config.group = GetPrivateProfileIntA("WS", "Group", 1, ".\\ws-compat.ini");
    config.backendPort = GetPrivateProfileIntA("WS", "BackendPort", 8012, ".\\ws-compat.ini");
    config.openingNode = GetPrivateProfileIntA("WS", "OpeningNode", 1, ".\\ws-compat.ini");
    GetPrivateProfileStringA("WS", "OpeningDate", "2026-11-27", value, sizeof(value), ".\\ws-compat.ini"); config.openingDate = value;
    GetPrivateProfileStringA("WS", "BackendKey", "", value, sizeof(value), ".\\ws-compat.ini"); config.backendKey = value;
    std::ifstream quests("commonconfig/setting/quest.txt",std::ios::binary);
    const std::string questText((std::istreambuf_iterator<char>(quests)),std::istreambuf_iterator<char>());
    QuestRoleIndices questProgress;
    auto questIds=ParseNativeQuestIds(questText,&questProgress);
    if(!questIds)throw std::runtime_error("Invalid native quest catalogue commonconfig/setting/quest.txt");
    config.questIds=std::move(*questIds);
    SetQuestRoleProgressCatalog(questProgress, config.questIds.contains(459) ||
        config.questIds.contains(473) || config.questIds.contains(485));
    std::ifstream equipment("equipment-template-ids.txt");
    std::uint32_t id=0; while(equipment >> id) config.equipmentIds.insert(id);
    std::ifstream bindings("item-bind-types.txt");
    unsigned kind=0;
    while(bindings>>id>>kind)if(id>0&&(kind<=4||kind==10))config.itemBindTypes.emplace(id,static_cast<std::uint8_t>(kind));
    std::ifstream teleportFile("ws-teleport-link-map.txt",std::ios::binary);
    const std::string teleportText((std::istreambuf_iterator<char>(teleportFile)),std::istreambuf_iterator<char>());
    auto teleportMap=ParseTeleportLinkMap(teleportText,
        "1CA31FEF17D17C499FBD4FB95A5AE3356CFD7486A931C637011CD3C01FE35D38",
        "10017B71C6B57A9E75C0300819DF98222EB27B8D19087BDF3279CBF8957A3FEA");
    if(!teleportMap)throw std::runtime_error("Invalid WS teleport link map; check selected client/native data provenance");
    config.teleportLinks=std::move(*teleportMap);
    // Configuration errors fail startup rather than falling back to an unauthenticated listener.
    if(config.backendKey.size() < 32 || config.backendKey.find_first_of("\r\n") != std::string::npos
        || config.port < 1 || config.port > 65535 || config.backendPort < 1 || config.backendPort > 65535
        || config.group == 0 || config.group >= 32 || config.area == 0)
        throw std::runtime_error("Invalid ws-compat.ini; check listener, realm and backend key");
#else
    if(config.enabled) throw std::runtime_error("WS backend transport is currently Windows only");
#endif
}
bool BeginAuthentication(std::uint32_t session, const std::string& ticket) {
    if(!config.enabled || pending.size() >= 16 || ticket.size() != 32
        || ticket.find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos) return false;
    if(std::any_of(pending.begin(), pending.end(), [session](const Pending& p){return p.session == session;})) return false;
    pending.push_back({session, std::async(std::launch::async, Consume, session, ticket)}); return true;
}
std::vector<Authentication> PollAuthentication() {
    std::vector<Authentication> results;
    for(auto p=pending.begin();p!=pending.end();) {
        if(p->result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++p; continue; }
        try { results.push_back(p->result.get()); } catch(...) {results.push_back({p->session,false,{}});}
        p=pending.erase(p);
    }
    return results;
}
}
