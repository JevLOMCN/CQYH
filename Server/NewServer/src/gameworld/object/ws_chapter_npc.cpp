#include "stdafx.h"
#include "ws_chapter_npc.h"

#include "game_world.h"
#include "id_def.h"
#include "item_bag.h"
#include "item.h"
#include "item_mgr.h"
#include <fstream>
#include <sstream>
#include "message_handler.h"
#include "money_def.h"
#include "npc.h"
#include "npc_data.h"
#include "role.h"
#include "scene.h"
#include "scene_data.h"
#include "spell_config.h"
#include "trade.h"
#include "team.h"
#include "dungeon_data.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <iterator>
#include <map>
#include <set>
#include <tuple>
#include <vector>

namespace cqyh::chapter_npc {
namespace {
struct Dialog {
    int scene, npc, quest;
    const char8_t* body;
    const char8_t* locked;
};

struct Route {
    int scene, npc, option, target, level, gold, x, y, z;
    int quest = 0;
    const char8_t* denied = nullptr;
};

#include "ws_chapter_npc_data.generated.h"

constexpr std::array ElementScenes{113, 115, 114, 116, 117}; // Client option positions 3–7.
constexpr int ElementNode = 2733;
constexpr int Seal = 7176;
constexpr int SealGuide = 7174;
constexpr int SealMap = 125;
constexpr int ForestKey = 90401;
constexpr int ForestFragment = 90402;

struct NodeState {
    std::set<UINT32> living;
    bool defeated = false;
};

std::map<UINT64, NodeState> nodesByScene;

bool IsElementMap(int map)
{
    return std::find(ElementScenes.begin(), ElementScenes.end(), map) != ElementScenes.end();
}

UINT64 ElementSceneKey(CNpc* npc)
{
    if (!npc || !npc->GetNpcData() || npc->GetNpcData()->nTemplateID != ElementNode || !npc->GetSpawnPoint() || npc->GetHostID() ||
        npc->IsPet() || npc->IsSummoned() || !npc->GetScene() || !IsElementMap(npc->GetScene()->GetSceneTempID()))
        return 0;
    auto* scene = npc->GetScene();
    return MakeSceneObjID(scene->GetSceneTempID(), scene->GetSceneID());
}

enum class SealState { Unobserved, Active, Defeated };

SealState CurrentSeal(CRole* role, int map)
{
    const auto* data = CDataManager<SCENE_DATA>::GetInstance().GetData(map);
    if (!data)
        return SealState::Unobserved;
    int id = role->GetScene()->GetSceneID();
    if (data->nType == estUnique)
        id = 1;
    else if (data->nType == estStatic)
        id = (id & 0xff000000) | 1;
    const auto key = MakeSceneObjID(map, id);
    const auto state = nodesByScene.find(key);
    auto* scene = CGameWorld::GetInstance().FindScene(key);
    if (state == nodesByScene.end() || !scene || scene->GetState() != edstRuning)
        return SealState::Unobserved;
    if (!state->second.living.empty())
        return SealState::Active;
    return state->second.defeated ? SealState::Defeated : SealState::Unobserved;
}

int Remaining(CRole* role)
{
    return int(std::count_if(ElementScenes.begin(), ElementScenes.end(),
        [role](int map) { return CurrentSeal(role, map) != SealState::Defeated; }));
}

const char* Text(const char8_t* value)
{
    return reinterpret_cast<const char*>(value);
}

const Dialog* FindDialog(CRole* role, CNpc* npc)
{
    if (!role || !npc || !npc->GetNpcData() || !role->GetScene() || role->GetScene() != npc->GetScene())
        return nullptr;
    const auto key = std::pair{role->GetScene()->GetSceneTempID(), npc->GetNpcData()->nTemplateID};
    const auto dialog = std::lower_bound(std::begin(Dialogs), std::end(Dialogs), key,
        [](const Dialog& entry, const auto& value) { return std::pair{entry.scene, entry.npc} < value; });
    return dialog != std::end(Dialogs) && std::pair{dialog->scene, dialog->npc} == key ? dialog : nullptr;
}

const Route* FindRoute(const Dialog& dialog, int option)
{
    const auto key = std::tuple{dialog.scene, dialog.npc, option};
    const auto route = std::lower_bound(std::begin(Routes), std::end(Routes), key,
        [](const Route& entry, const auto& value) { return std::tuple{entry.scene, entry.npc, entry.option} < value; });
    return route != std::end(Routes) && std::tuple{route->scene, route->npc, route->option} == key ? route : nullptr;
}

bool NeedsQuest(CRole* role, const Dialog& dialog)
{
    return dialog.quest && !role->GetQuestList().IsQuestCompleted(dialog.quest);
}

bool IsSealDialog(const Dialog& dialog)
{
    return dialog.scene == SealMap && (dialog.npc == Seal || dialog.npc == SealGuide);
}

const char* SealText(CRole* role, const Dialog& dialog, std::string& storage)
{
    const int left = Remaining(role);
    if (!left && dialog.npc == Seal)
        return Text(dialog.locked);
    storage = Text(dialog.body);
    const auto placeholder = storage.find("`~");
    if (placeholder != std::string::npos)
        storage.replace(placeholder, 2, std::to_string(left));
    return storage.c_str();
}

const char* StatusText(CRole* role, const Dialog& dialog, std::string& storage)
{
    if (IsSealDialog(dialog))
        return SealText(role, dialog, storage);
    if (*dialog.locked) {
        const auto* route = FindRoute(dialog, 1);
        if (NeedsQuest(role, dialog) || (route && role->GetLevel() < route->level))
            return Text(dialog.locked);
    }
    return Text(dialog.body);
}

void Say(CRole* role, CNpc* npc, const char8_t* text)
{
    CCliMessageHandler::GetInstance().DoOpenDialog(role, npc->GetObjID(), Text(text));
}

bool Teleport(CRole* role, const Route& route)
{
    if (route.target == route.scene)
        return role->JumpTo(route.x * POINT_PER_CM, route.y * POINT_PER_CM, route.z * POINT_PER_CM, role->GetFaceDirection());
    return CGameWorld::GetInstance().JumpTo(role, route.target, 0, route.x * POINT_PER_CM,
        route.y * POINT_PER_CM, route.z * POINT_PER_CM, role->GetFaceDirection());
}
}

#include "forest-dungeon.inc"
#include "ws_scholar.inc"
#include "ws_isles.inc"

void NodeAppeared(CNpc* npc)
{
    if (const auto key = ElementSceneKey(npc); key && !npc->IsDead() && npc->GetHp() > 0) {
        auto& node = nodesByScene[key];
        node.living.insert(npc->GetObjID());
        node.defeated = false;
    }
}

void NodeDied(CNpc* npc)
{
    const auto key = ElementSceneKey(npc);
    if (const auto state = nodesByScene.find(key); key && state != nodesByScene.end() &&
        state->second.living.erase(npc->GetObjID()) && state->second.living.empty())
        state->second.defeated = true;
}

void NodeRemoved(CNpc* npc)
{
    const auto key = ElementSceneKey(npc);
    if (const auto state = nodesByScene.find(key); key && state != nodesByScene.end() &&
        state->second.living.erase(npc->GetObjID()) && state->second.living.empty())
        nodesByScene.erase(state); // Unloading a living node is never a kill.
}

const char* InteractionText(CRole* role, CNpc* npc, std::string& storage)
{
    if(auto* text=isles::Root(role,npc))return text;
    if (scholar::Matches(role,npc)) { storage=scholar::Root(role,npc); return storage.c_str(); }
    if (const auto* dialog = FindDialog(role, npc))
        return StatusText(role, *dialog, storage);
    return nullptr;
}

bool SelectOption(CRole* role, CNpc* npc, int option, int& result)
{
    if(isles::Select(role,npc,option,result))return true;
    if (scholar::Select(role,npc,option,result)) return true;
    const auto* dialog = FindDialog(role, npc);
    if (!dialog)
        return false;
    result = role->CanInteract(npc);
    if (result != errSuccess)
        return true;

    if (IsSealDialog(*dialog) && option >= 3 && option <= 7) {
        const auto state = CurrentSeal(role, ElementScenes[option - 3]);
        if (state == SealState::Defeated)
            Say(role, npc, u8"当前地图的元素节点已经被击破。<#SO:2>好的<#SO/>");
        else if (state == SealState::Active)
            Say(role, npc, u8"当前地图的元素节点仍然存在着。<#SO:2>好的<#SO/>");
        else
            Say(role, npc, u8"当前地图的元素节点尚未确认刷新。<#SO:2>好的<#SO/>");
        return true;
    }

    if (dialog->scene == 102 && dialog->npc == 6609 && option == 2 && !NeedsQuest(role, *dialog)) {
        char reputation[128]{};
        snprintf(reputation, sizeof(reputation), Text(u8"您当前在雪域的威名值为%d点"), role->GetReputation().GetValue(23));
        CCliMessageHandler::GetInstance().DoOpenDialog(role, npc->GetObjID(), reputation);
        return true;
    }

    const bool forestKeeper = dialog->scene == 106 && dialog->npc == 6594;
    if (forestKeeper && option == 3) {
        BeginForestDungeon(role, npc);
        return true;
    }
    auto* bag = role->GetItemBag();
    if (forestKeeper && (option == 1 || option == 2) && (role->GetTrade()->IsTrading() || role->GetMoveState() == CMS_STALL)) {
        Say(role, npc, u8"请先结束交易或摆摊。");
        return true;
    }
    if (forestKeeper && option == 2) {
        if (bag->GetItemCount(ForestFragment) < 5) {
            Say(role, npc, u8"需要5个幻境密钥碎片才可兑换幻境密钥。");
            return true;
        }
        if (bag->AddItem(ForestKey, 1, ITEMLOG_EXCHANGE, dialog->npc, FALSE) != errSuccess) {
            Say(role, npc, u8"无法领取幻境密钥，请检查背包空间。");
            return true;
        }
        if (bag->DeleteItemId(ForestFragment, 5, ITEMLOG_EXCHANGE, FALSE, dialog->npc) != errSuccess) {
            bag->DeleteItemId(ForestKey, 1, ITEMLOG_EXCHANGE, FALSE, dialog->npc);
            Say(role, npc, u8"兑换失败，请重新确认碎片数量。");
            return true;
        }
        Say(role, npc, u8"已使用5个幻境密钥碎片兑换1个幻境密钥。");
        return true;
    }
    if (forestKeeper && option == 1 && !bag->GetItemCount(ForestKey)) {
        Say(role, npc, u8"需要一把幻境密钥才能前往古树栖息地。");
        return true;
    }

    const auto* route = FindRoute(*dialog, option);
    if (!route)
        return true; // The native UI closes on acknowledgement and cancellation.
    if (NeedsQuest(role, *dialog))
        return true; // Number 1 on the locked dialog is only an acknowledgement.
    if (route->quest && !role->GetQuestList().IsQuestCompleted(route->quest)) {
        Say(role, npc, route->denied);
        return true;
    }
    if (IsSealDialog(*dialog) && Remaining(role)) {
        std::string notice;
        CCliMessageHandler::GetInstance().DoOpenDialog(role, npc->GetObjID(), SealText(role, *dialog, notice));
        return true;
    }

    const auto* target = CDataManager<SCENE_DATA>::GetInstance().GetData(route->target);
    if (!target) {
        Say(role, npc, u8"目的地暂不可用，请稍后再试。");
        return true;
    }
    // Only Lin Wei uses the current client admission (30) instead of the
    // legacy map-123 threshold (50). Other entrances retain their own rules.
    const bool linWei = dialog->scene == 102 && dialog->npc == 8230 && route->target == 123 && option == 1;
    if (linWei && role->GetLevel() < route->level) {
        Say(role, npc, u8"请达到30级后再前往石原荒漠。");
        return true;
    }
    const int minLevel = linWei ? route->level : (std::max)({route->level, target->nMinPlayerLevel, target->nMinPortalLevel});
    if (role->GetLevel() < minLevel || (target->nMaxPlayerLevel > 0 && role->GetLevel() > target->nMaxPlayerLevel) ||
        (target->nMaxPortalLevel > 0 && role->GetLevel() > target->nMaxPortalLevel)) {
        Say(role, npc, *dialog->locked ? dialog->locked : u8"当前等级不符合要求，暂时无法前往。");
        return true;
    }

    if (route->gold && role->GetItemBag()->GetMoney(MONEYTYPE_02) < route->gold) {
        Say(role, npc, u8"金币不足，无法传送。");
        return true;
    }
    if (!Teleport(role, *route)) {
        Say(role, npc, u8"暂时无法传送到目的地，请稍后再试。");
        return true;
    }
    if (forestKeeper)
        bag->DeleteItemId(ForestKey, 1, ITEMLOG_EXCHANGE, FALSE, dialog->npc);
    if (route->gold)
        role->GetItemBag()->SubMoney(MONEYTYPE_02, route->gold, MONEYLOG_TELEPORT_PLATFORM, 0);
    return true;
}
}
