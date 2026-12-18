#include "stdafx.h"
#include "ws_island_faction.h"
#include "ws_elite_runtime.h"

#include "game_world.h"
#include "message_handler.h"
#include "npc.h"
#include "npc_data.h"
#include "npc_def.h"
#include "role.h"
#include "scene.h"
#include "scene_data.h"
#include "score_def.h"
#include "ws_elite_catalog.generated.h"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <compare>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace cqyh::elite_panel {
namespace {
constexpr std::uint16_t kDelta = 743;
constexpr std::uint16_t kSnapshot = 744;
constexpr int kPanelLine = 1; // The client keys a row by (scene template, NPC), not native instance ID.
constexpr int kSharedGroup = -1;  // Native estUnique scenes are accessible from every group.
constexpr unsigned kReconcileSeconds = 20;
constexpr unsigned kLogInterval = 120;
constexpr unsigned kMaximumScheduleBytes = 256 * 1024;
constexpr unsigned kRowSize = 12;

using Identity = std::uint32_t;
using ObjectID = std::uint32_t;

struct Observation {
    Identity key;
    int group;
    int instance;
    bool alive;
    std::uint32_t respawn;
    bool operator==(const Observation&) const = default;
};

struct Window {
    Identity key;
    std::time_t start;
    unsigned interval;
    unsigned count;
};

struct Row {
    Identity key = 0;
    bool alive = false;
    std::uint32_t next = 0;
    bool operator==(const Row&) const = default;
};

using Rows = std::map<Identity, Row>;
using Groups = std::map<int, Rows>;
using Instance = std::pair<unsigned, int>;

struct WorldRows {
    Groups groups;
    std::map<Instance, Rows> instances;
};

struct View {
    int group;
    unsigned localMap;
    int localInstance;
    auto operator<=>(const View&) const = default;
};

struct Viewer {
    ObjectID role;
    View view;
    std::shared_ptr<const Rows> sent;
    std::uint64_t seen;
};

std::map<ObjectID, Observation> observations;
WorldRows worldRows;
std::map<View, std::shared_ptr<const Rows>> projections;
std::map<UINT32, Viewer> viewers;
std::uint64_t broadcastSequence = 0;
bool dirty = true;
std::uint32_t nextWindow = 0;
std::uint32_t lastScan = 0;
std::uint32_t lastCoverageLog = 0;
bool seededForFirstViewer = false;
std::map<Identity, unsigned> unmappedLive;

Identity CatalogIdentity(int scene, int nativeTemplate)
{
    if (scene <= 0 || scene > 65535 || nativeTemplate <= 0 || nativeTemplate > 65535)
        return 0;
    const auto scenePrefix = static_cast<Identity>(scene) << 16;
    auto result = scenePrefix | static_cast<Identity>(nativeTemplate);
    const auto alias = std::lower_bound(catalog::aliases.begin(), catalog::aliases.end(), result,
        [](const catalog::Alias& entry, Identity key) { return entry.nativeKey < key; });
    if (alias != catalog::aliases.end() && alias->nativeKey == result) {
        if (!alias->clientTemplate)
            return 0;
        result = scenePrefix | alias->clientTemplate;
    }
    return std::binary_search(std::begin(catalog::keys), std::end(catalog::keys), result) ? result : 0;
}

bool PublicScene(CScene* scene)
{
    if (!scene || !scene->GetSceneData() || scene->GetState() != edstRuning)
        return false;
    const auto type = scene->GetSceneData()->nType;
    if (type == estUnique)
        return scene->GetSceneID() == 1;
    return (type == estStatic || type == estLine) && (scene->GetSceneID() & 0xffffff) != 0;
}

int PanelGroup(CScene* scene)
{
    return scene->GetSceneData()->nType == estUnique ? kSharedGroup : scene->GetServerGroup();
}

// Private dungeon NPCs only participate in the snapshot for their own instance.
bool CatalogDungeon(CScene* scene)
{
    return scene && scene->GetSceneData() && scene->GetState() == edstRuning &&
           scene->GetSceneData()->nType == estDungeon && scene->GetSceneTempID() == 208;
}

bool PublicCombatNpc(CNpc* npc)
{
    return npc && npc->GetNpcData() && !npc->GetHostID() && !npc->IsPet() &&
           !npc->IsSummoned() && !npc->IsDeleteSelf() && (PublicScene(npc->GetScene()) || CatalogDungeon(npc->GetScene())) &&
           (npc->GetQuality() == nqElite || npc->GetQuality() == nqBoss);
}

Identity ObservedIdentity(CNpc* npc)
{
    if (!PublicCombatNpc(npc))
        return 0;
    return CatalogIdentity(npc->GetScene()->GetSceneTempID(), npc->GetNpcData()->nTemplateID);
}

void Observe(CNpc* npc, bool alive, std::uint32_t deadline)
{
    const auto key = ObservedIdentity(npc);
    if (!key)
        return;
    auto* scene = npc->GetScene();
    observations.insert_or_assign(npc->GetObjID(),
        Observation{key, PanelGroup(scene), scene->GetSceneID(), alive, deadline});
    dirty = true;
}

bool LiveInScene(CNpc* npc)
{
    return npc && npc->GetRegion() && !npc->IsDead() && npc->GetHp() > 0;
}

void ReconcileWorld(std::uint32_t now, bool firstViewer = false)
{
    if (!firstViewer && lastScan && now >= lastScan && now - lastScan < kReconcileSeconds)
        return;
    lastScan = now;
    auto& world = CGameWorld::GetInstance();
    std::map<ObjectID, Observation> current;
    unmappedLive.clear();
    for (const auto& [object, value] : observations) {
        if (value.alive)
            continue;
        auto* npc = world.FindNpc(object);
        if (ObservedIdentity(npc) == value.key && PanelGroup(npc->GetScene()) == value.group &&
            npc->GetScene()->GetSceneID() == value.instance)
            current.emplace(object, value);
    }
    auto visit = [&](UINT32, CNpc* npc) -> BOOL {
        if (!PublicCombatNpc(npc) || !LiveInScene(npc))
            return TRUE;
        const auto key = ObservedIdentity(npc);
        if (key) {
            auto* scene = npc->GetScene();
            current.insert_or_assign(npc->GetObjID(),
                Observation{key, PanelGroup(scene), scene->GetSceneID(), true, 0});
        } else {
            const auto* data = npc->GetNpcData();
            if (data->nSpecies >= spcHumanlike && data->nSpecies <= spcElements) {
                const auto identity = (static_cast<Identity>(npc->GetScene()->GetSceneTempID()) << 16) |
                                      (static_cast<Identity>(data->nTemplateID) & 0xffff);
                ++unmappedLive[identity];
            }
        }
        return TRUE;
    };
    // Most updates use NPC lifecycle hooks. The bounded pool scan also covers
    // actors initialized during scene startup, or finalized after AddNpc.
    world.TraverseNpc(visit);
    if (current != observations) {
        observations.swap(current);
        dirty = true;
    }
    // A line or a unique scene can open or close with no panel NPC in its pool.
    // Re-evaluate the real scheduled windows against the public scene set.
    dirty = true;
}

std::vector<Window> ReadActivitySchedules()
{
    // Read the same literal table used by Manage's activity/main.lua. A fresh Lua
    // state has no file, process or networking libraries and never registers a timer.
    const std::string name = std::string(CGameWorld::GetInstance().GetConfigPath()) +
                             "/script/activity/spawn_npc.lua";
    std::ifstream source(name, std::ios::binary | std::ios::ate);
    if (!source || source.tellg() <= 0 || source.tellg() > kMaximumScheduleBytes)
        return {};
    std::string content(static_cast<std::size_t>(source.tellg()), '\0');
    source.seekg(0);
    if (!source.read(content.data(), content.size()))
        return {};
    if (content.starts_with("\xEF\xBB\xBF"))
        content.erase(0, 3);
    std::unique_ptr<lua_State, decltype(&lua_close)> lua(luaL_newstate(), lua_close);
    if (!lua || luaL_loadbuffer(lua.get(), content.data(), content.size(), name.c_str()) != 0 ||
        lua_pcall(lua.get(), 0, 0, 0) != 0) {
        WRN("Elite panel cannot read the activity NPC schedule");
        return {};
    }

    auto* l = lua.get();
    lua_getglobal(l, "SPAWN_NPC");
    if (!lua_istable(l, -1))
        return {};

    std::vector<Window> windows;
    const int root = lua_gettop(l);
    const int count = static_cast<int>(lua_objlen(l, root));
    for (int i = 1; i <= count; ++i) {
        lua_settop(l, root);
        lua_rawgeti(l, root, i);
        if (!lua_istable(l, -1))
            continue;
        const int entry = lua_gettop(l);
        lua_getfield(l, entry, "closed");
        if (lua_toboolean(l, -1))
            continue;
        lua_getfield(l, entry, "time");
        const char* when = lua_tostring(l, -1);
        std::tm time{};
        unsigned interval = 0, repeats = 0;
        if (!when || std::sscanf(when, "%d-%d-%d %d:%d:%d %u %u", &time.tm_year, &time.tm_mon,
            &time.tm_mday, &time.tm_hour, &time.tm_min, &time.tm_sec, &interval, &repeats) != 8 ||
            !interval || !repeats)
            continue;
        lua_getfield(l, entry, "npc");
        if (!lua_istable(l, -1) || lua_objlen(l, -1) != 1)
            continue; // Random template picks cannot forecast an individual panel row.
        lua_rawgeti(l, -1, 1);
        const int npc = static_cast<int>(lua_tointeger(l, -1));
        lua_getfield(l, entry, "pos");
        if (!lua_istable(l, -1) || lua_objlen(l, -1) != 1)
            continue; // Likewise for random destination maps.
        lua_rawgeti(l, -1, 1);
        if (!lua_istable(l, -1))
            continue;
        lua_getfield(l, -1, "scene");
        const auto key = CatalogIdentity(static_cast<int>(lua_tointeger(l, -1)), npc);
        if (!key)
            continue;
        time.tm_year -= 1900;
        --time.tm_mon;
        time.tm_isdst = -1;
        const auto start = std::mktime(&time);
        if (start > 0)
            windows.push_back({key, start, interval, repeats});
    }
    INF("Elite panel loaded %u deterministic schedule slots", static_cast<unsigned>(windows.size()));
    return windows;
}

std::uint32_t NextWindow(const Window& window, std::uint32_t now)
{
    const auto start = static_cast<std::uint64_t>(window.start);
    // Manage considers a slot due, rather than expired, at its exact second.
    const auto elapsed = now > start ? (now - start + window.interval - 1) / window.interval : 0;
    if (elapsed >= window.count)
        return 0;
    const auto result = start + elapsed * window.interval;
    return result <= (std::numeric_limits<std::uint32_t>::max)() ? static_cast<std::uint32_t>(result) : 0;
}

void Merge(Rows& rows, Identity key, bool alive, std::uint32_t next)
{
    auto& row = rows[key];
    row.key = key;
    row.alive |= alive;
    if (next && (!row.next || next < row.next))
        row.next = next;
}

WorldRows CollectRows(std::uint32_t now)
{
    static const auto schedule = ReadActivitySchedules();
    WorldRows result;
    nextWindow = 0;
    auto& world = CGameWorld::GetInstance();
    const auto add = [&](CScene* scene, Identity key, bool alive, std::uint32_t next) {
        const auto publish = [&](Rows& rows) {
            Merge(rows, key, alive, next);
            // Legacy 5550 and 5500 both describe the same Flame Demon on this map.
            if (key == ((226u << 16) | 5500u))
                Merge(rows, (226u << 16) | 5550u, alive, next);
        };
        if (CatalogDungeon(scene)) {
            publish(result.instances[{208u, scene->GetSceneID()}]);
            return;
        }
        publish(result.groups[PanelGroup(scene)]);
        if (scene->GetSceneData()->nType == estLine) {
            const auto map = static_cast<unsigned>(scene->GetSceneTempID());
            publish(result.instances[{map, scene->GetSceneID()}]);
        }
    };
    for (const auto& [object, value] : observations) {
        auto* npc = world.FindNpc(object);
        // Some spell constructors add their NPC to a scene before setting
        // summon ownership. Read those flags after construction as well.
        if (ObservedIdentity(npc) == value.key && PanelGroup(npc->GetScene()) == value.group &&
            npc->GetScene()->GetSceneID() == value.instance)
            add(npc->GetScene(), value.key, value.alive && LiveInScene(npc), value.respawn);
    }

    auto visit = [&](UINT64, CScene* scene) -> BOOL {
        if (!PublicScene(scene))
            return TRUE;
        if (scene->GetSceneTempID()==106) {
            for (const unsigned id : {2788u,2789u}) {
                const auto refresh=cqyh::island_faction::PendingBossTime(scene,id);
                if (refresh) {
                    add(scene,(106u<<16)|id,false,refresh);
                    if (!nextWindow || refresh<nextWindow) nextWindow=refresh;
                }
            }
        }
        for (const auto& window : schedule) {
            if ((window.key >> 16) != static_cast<unsigned>(scene->GetSceneTempID()))
                continue;
            const auto next = NextWindow(window, now);
            if (!next)
                continue;
            if (!nextWindow || next < nextWindow)
                nextWindow = next;
            add(scene, window.key, false, next);
        }
        return TRUE;
    };
    world.TraverseScene(visit);
    const auto keepRealDeadline = [](auto& partitions) {
        for (auto& [_, rows] : partitions)
            for (auto& [key, row] : rows)
                if (row.alive)
                    row.next = 0;
    };
    keepRealDeadline(result.groups);
    keepRealDeadline(result.instances);
    return result;
}

void Put(std::vector<unsigned char>& out, std::uint32_t value, unsigned bytes)
{
    for (unsigned i = 0; i < bytes; ++i) {
        out.push_back(static_cast<unsigned char>(value));
        value >>= 8;
    }
}

void EncodeRow(std::vector<unsigned char>& out, const Row& row)
{
    // Native WorldMap type is independent of alive/future. Confirmed by its
    // actual All/Boss/Elite/Portal TypeList: [0..4]/[1,2]/[0]/[3,4].
    Put(out, row.alive ? 1 : 0, 1);
    Put(out, std::binary_search(std::begin(catalog::bosses), std::end(catalog::bosses), row.key) ? 1 : 0, 1);
    Put(out, row.key & 0xffff, 2);
    Put(out, row.key >> 16, 2);
    Put(out, kPanelLine, 2);
    Put(out, row.alive ? 0 : row.next, 4);
}

std::vector<unsigned char> EncodeSnapshot(const Rows& rows)
{
    std::vector<unsigned char> body;
    body.reserve(4 + kRowSize * rows.size());
    Put(body, static_cast<std::uint32_t>(rows.size()), 4);
    for (const auto& [_, row] : rows)
        EncodeRow(body, row);
    return body;
}

bool Send(CRole* role, std::uint16_t opcode, const std::vector<unsigned char>& body)
{
    return CCliMessageHandler::GetInstance().DoWsAppearance(role, opcode,
        reinterpret_cast<const char*>(body.data()), static_cast<UINT32>(body.size()), FALSE);
}

View CharacterView(CRole* role)
{
    auto* scene = role->GetScene();
    if ((PublicScene(scene) && scene->GetSceneData()->nType == estLine) || CatalogDungeon(scene)) {
        return {role->GetServerGroup(), static_cast<unsigned>(scene->GetSceneTempID()),
            scene->GetSceneID()};
    }
    return {role->GetServerGroup(), 0, 0};
}

Rows ProjectRows(const WorldRows& actual, const View& view)
{
    Rows rows;
    for (const int group : {view.group, kSharedGroup}) {
        const auto it = actual.groups.find(group);
        if (it == actual.groups.end())
            continue;
        for (const auto& [key, row] : it->second) {
            if ((key >> 16) != view.localMap)
                Merge(rows, key, row.alive, row.next);
        }
    }
    const auto local = actual.instances.find({view.localMap, view.localInstance});
    if (local != actual.instances.end())
        rows.insert(local->second.begin(), local->second.end());
    return rows;
}

std::shared_ptr<const Rows> ViewRows(const View& view)
{
    const auto it = projections.find(view);
    if (it != projections.end())
        return it->second;
    return projections.emplace(view, std::make_shared<const Rows>(ProjectRows(worldRows, view))).first->second;
}

std::vector<std::vector<unsigned char>> DiffRows(const Rows& previous, const Rows& current)
{
    std::vector<std::vector<unsigned char>> deltas;
    for (const auto& [key, row] : current) {
        const auto it = previous.find(key);
        if (it == previous.end() || it->second != row)
            EncodeRow(deltas.emplace_back(), row);
    }
    for (const auto& [key, _] : previous)
        if (!current.contains(key))
            EncodeRow(deltas.emplace_back(), Row{key});
    return deltas;
}

void UpdateWorldRows(std::uint32_t now)
{
    static std::array<std::uint32_t,2> previousPlan{};
    const std::array currentPlan{cqyh::island_faction::PendingBossTime(nullptr,2788),
                                 cqyh::island_faction::PendingBossTime(nullptr,2789)};
    if (previousPlan!=currentPlan) {
        previousPlan=currentPlan;
        dirty=true;
    }
    if (!dirty && (!nextWindow || now < nextWindow))
        return;
    worldRows = CollectRows(now);
    projections.clear();
    dirty = false;
}

void LogCoverage(const Groups& groups, std::uint32_t now)
{
    if (lastCoverageLog && now >= lastCoverageLog && now - lastCoverageLog < kLogInterval)
        return;
    lastCoverageLog = now;
    const auto stats = [](const auto& numbers) {
        std::string value;
        for (const auto& [key, count] : numbers) {
            if (value.size() > 300) { value += ",..."; break; }
            if (!value.empty()) value += ',';
            value += std::to_string(key) + ':' + std::to_string(count);
        }
        return value;
    };
    Rows global;
    for (const auto& [_, rows] : groups) {
        for (const auto& [key, row] : rows)
            Merge(global, key, row.alive, row.next);
    }
    std::map<unsigned, unsigned> perMap;
    unsigned alive = 0, future = 0, liveMissing = 0;
    for (const auto& [key, row] : global) {
        ++perMap[key >> 16];
        alive += row.alive;
        future += !row.alive && row.next != 0;
    }
    std::string missing;
    for (const auto& [key, count] : unmappedLive) {
        liveMissing += count;
        if (missing.size() < 300) {
            if (!missing.empty()) missing += ',';
            missing += std::to_string(key >> 16) + '/' + std::to_string(key & 0xffff) + ':' + std::to_string(count);
        }
    }
    INF("Elite panel coverage keys=%u alive=%u future=%u maps=%u map_rows=%s "
        "unmapped_live=%u unmapped_scene_templates=%u sample=%s",
        static_cast<unsigned>(global.size()), alive, future, static_cast<unsigned>(perMap.size()),
        stats(perMap).c_str(), liveMissing, static_cast<unsigned>(unmappedLive.size()), missing.c_str());
}
}

void OnAppeared(CNpc* npc)
{
    if (npc && !npc->IsDead() && npc->GetHp() > 0)
        Observe(npc, true, 0);
}

void OnDied(CNpc* npc)
{
    Observe(npc, false, 0);
}

void OnRemoved(CNpc* npc)
{
    if (npc && observations.erase(npc->GetObjID()))
        dirty = true;
}

void OnRespawnScheduled(CNpc* npc, std::int64_t frame)
{
    auto& world = CGameWorld::GetInstance();
    const auto frames = (std::max)(std::int64_t{0}, frame - world.GetGameFrame());
    const auto due = static_cast<std::uint64_t>(world.GetGameTime()) + (frames + GAME_FPS - 1) / GAME_FPS;
    if (due <= (std::numeric_limits<std::uint32_t>::max)())
        Observe(npc, false, static_cast<std::uint32_t>(due));
}

void SendSnapshot(CRole* role)
{
    if (!role || !role->GetScene())
        return;
    const auto now = CGameWorld::GetInstance().GetGameTime();
    ReconcileWorld(now, !seededForFirstViewer);
    seededForFirstViewer = true;
    UpdateWorldRows(now);
    const auto view = CharacterView(role);
    auto rows = ViewRows(view);
    const auto sent = Send(role, kSnapshot, EncodeSnapshot(*rows));
    viewers.insert_or_assign(role->GetSessionID(),
        Viewer{role->GetObjID(), view, sent ? rows : nullptr, broadcastSequence});
    if (view.localMap) {
        const auto local = worldRows.instances.find({view.localMap, view.localInstance});
        const auto alive = local == worldRows.instances.end() ? 0 :
            std::count_if(local->second.begin(), local->second.end(), [](const auto& entry) { return entry.second.alive; });
        INF("Elite panel line snapshot map=%u instance=%d alive=%u",
            view.localMap, view.localInstance, static_cast<unsigned>(alive));
    }
    LogCoverage(worldRows.groups, now);
}

void PublishChanges()
{
    auto& world = CGameWorld::GetInstance();
    const auto now = world.GetGameTime();
    ReconcileWorld(now);
    UpdateWorldRows(now);
    ++broadcastSequence;
    using Projection = std::shared_ptr<const Rows>;
    std::map<std::pair<Projection, Projection>, std::vector<std::vector<unsigned char>>> diffs;
    auto send = [&](UINT32, CRole* role) -> BOOL {
        if (!role || role->GetState() != rsPlaying || !role->GetScene())
            return TRUE;
        const auto view = CharacterView(role);
        auto& viewer = viewers[role->GetSessionID()];
        viewer.seen = broadcastSequence;
        const auto current = ViewRows(view);
        bool sent = true;
        if (!viewer.sent || viewer.role != role->GetObjID() || viewer.view != view) {
            sent = Send(role, kSnapshot, EncodeSnapshot(*current));
        } else if (viewer.sent != current) {
            const auto [diff, inserted] = diffs.try_emplace({viewer.sent, current});
            if (inserted)
                diff->second = DiffRows(*viewer.sent, *current);
            for (const auto& body : diff->second) {
                if (!Send(role, kDelta, body)) {
                    sent = false;
                    break;
                }
            }
        }
        // If a partial batch failed, a complete snapshot on the next tick
        // repairs even those keys whose value changed again before the retry.
        viewer = {role->GetObjID(), view, sent ? current : nullptr, broadcastSequence};
        return TRUE;
    };
    world.TraverseRole(send);
    std::erase_if(viewers, [](const auto& item) { return item.second.seen != broadcastSequence; });
    if (seededForFirstViewer)
        LogCoverage(worldRows.groups, now);
}
}
