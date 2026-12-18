#include "stdafx.h"
#include "ws_luck_runtime.h"

#include "game_world.h"
#include "message_handler.h"
#include "npc.h"
#include "npc_data.h"
#include "region.h"
#include "role.h"
#include "scene.h"
#include "server_config.h"

#include <cstring>
#include <limits>
#include <string>
#include <string_view>

namespace cqyh::luck {
namespace {
constexpr int VeteranTemplate=6798;

const char* Text(const char8_t* text) { return reinterpret_cast<const char*>(text); }

void Notify(CRole* role, const char8_t* text)
{
    const auto* message=Text(text);
    CCliMessageHandler::GetInstance().DoChatMessage(role->GetSessionID(), "", 0, role->GetObjID(),
        cltTvShow, message, static_cast<INT32>(std::strlen(message) + 1));
}

void Send(CRole* role, UINT16 opcode, std::uint32_t value)
{
    CCliMessageHandler::GetInstance().DoWsAppearance(role, opcode, reinterpret_cast<const char*>(&value), sizeof(value), FALSE);
}

bool IsOwnedMonster(CCharacter* target)
{
    if (!target || target->GetObjType() != otNpc || target->GetHostID() || target->IsDead())
        return false;
    const auto* data=static_cast<CNpc*>(target)->GetNpcData();
    return data && data->bProfit && !data->bNeverBeHit && !data->bInvincible;
}

CRole* Owner(CCharacter* target, INT64& remainingFrames)
{
    auto& world=CGameWorld::GetInstance();
    UINT32 ownerId=target->GetExclusiveOwnerID();
    if (ownerId)
        remainingFrames=(std::numeric_limits<INT64>::max)();
    else
    {
        ownerId=target->GetDropOwnerID();
        remainingFrames=INT64(target->GetLastHurtFrame()) + CONVERT_TIME(g_GWConfig.nLastHurtResetTime) - world.GetGameFrame();
    }
    if (!ownerId || remainingFrames <= 0)
        return nullptr;
    auto* owner=world.FindValidCharacter(ownerId);
    if (owner && owner->GetScene() == target->GetScene() && owner->GetHostID())
        owner=world.FindValidCharacter(owner->GetHostID());
    return owner && owner->GetObjType() == otRole && owner->GetScene() == target->GetScene()
        ? static_cast<CRole*>(owner) : nullptr;
}
}

void Sync(CRole* role)
{
    const auto value=Value(role->GetVariable(ValueVariable));
    Send(role, ValuePacket, value);
    Send(role, EnabledPacket, IsActive(role->GetLevel(), value, role->GetVariable(ClosedVariable) != 0));
}

void SetMode(CRole* role, bool open)
{
    if (!role || !role->GetScene())
        return;
    const bool closed=role->GetVariable(ClosedVariable) != 0;
    const auto value=Value(role->GetVariable(ValueVariable));
    const char8_t* response;
    if (role->GetLevel() < MinimumLevel)
        response=u8"达到10级后可领取并使用鸿运值。";
    else if (open && value == 0)
        response=u8"鸿运值不足，请到盟重老兵处领取后再开启。";
    else
    {
        if (closed == open)
        {
            role->SetVariable(ClosedVariable, open ? 0 : 1);
            CCliMessageHandler::GetInstance().DoSaveRole(role, FALSE);
        }
        response=open ? u8"已开启鸿运效果。" : u8"已关闭鸿运效果。";
    }
    Sync(role);
    Notify(role, response);
}

bool ApplyOption(CRole* role, int option)
{
    if (option != ClaimOption && option != ToggleOption)
        return false;
    auto* npc=CGameWorld::GetInstance().FindNpc(role->GetInteractNpc());
    if (!npc || !npc->GetNpcData() || npc->GetNpcData()->nTemplateID != VeteranTemplate || role->CanInteract(npc) != errSuccess)
        return false;
    if (role->GetLevel() < MinimumLevel)
    {
        Notify(role, u8"达到10级后可领取并使用鸿运值。");
        return true;
    }
    if (option == ToggleOption)
    {
        SetMode(role, !IsActive(role->GetLevel(), role->GetVariable(ValueVariable),
            role->GetVariable(ClosedVariable) != 0));
        return true;
    }

    auto& world=CGameWorld::GetInstance();
    const auto now=world.GetGameTime();
    if (ClaimedToday(role->GetVariable(LastClaimVariable), now, world.GetTimeZone()))
        Notify(role, u8"今天已经领取过鸿运值，请明天再来。");
    else if (const int before=Value(role->GetVariable(ValueVariable)); before == MaximumValue)
        Notify(role, u8"鸿运值已达10000上限。");
    else
    {
        const auto& privilege=role->GetWsPrivilege().State();
        role->SetVariable(LastClaimVariable, now);
        role->SetVariable(ValueVariable, Value(before + DailyValue(privilege.Active(now) ? privilege.Current() : 0)));
        role->AddVariable(ClaimCountVariable, 1);
        Sync(role);
        Notify(role, u8"领取今日鸿运值成功，祝您好运不断！");
    }
    return true;
}

void AddVeteranOptions(CRole* role, unsigned npcId, const char*& content, std::string& expanded)
{
    if (!role || !content || !std::string_view(content).ends_with("<#T:666530>"))
        return;
    auto* npc=CGameWorld::GetInstance().FindNpc(npcId);
    if (!npc || !npc->GetNpcData() || npc->GetNpcData()->nTemplateID != VeteranTemplate)
        return;
    expanded=content;
    expanded+=Text(u8"<#SO:900081>领取鸿运值<#SO/>");
    const bool active=IsActive(role->GetLevel(), role->GetVariable(ValueVariable), role->GetVariable(ClosedVariable) != 0);
    expanded+=Text(active ? u8"<#SO:900082>关闭鸿运效果<#SO/>" : u8"<#SO:900082>开启鸿运效果<#SO/>");
    content=expanded.c_str();
}

bool ConsumeForDrop(CRole* role, CScene* scene, unsigned victimId)
{
    if (!role || !scene || !EnabledScene(scene->GetSceneTempID()) || role->GetScene() != scene ||
        role->GetLevel() < MinimumLevel || role->GetVariable(ClosedVariable) || GetTypeFromID(victimId) != otNpc)
        return false;
    auto* victim=CGameWorld::GetInstance().FindNpc(victimId);
    if (!victim || !victim->GetNpcData() || victim->GetScene() != scene || victim->GetHostID() ||
        victim->GetQuality() < nqNormal1 || victim->GetQuality() > nqElite)
        return false;
    const auto value=Value(role->GetVariable(ValueVariable));
    if (!value)
        return false;
    role->SetVariable(ValueVariable, value - 1);
    Send(role, ValuePacket, value - 1);
    if (value == 1)
        Send(role, EnabledPacket, 0);
    return true;
}

void SendOwner(CRole* viewer, CCharacter* target)
{
    if (!viewer || !IsOwnedMonster(target) || viewer->GetScene() != target->GetScene() ||
        !viewer->GetRegion() || !target->GetRegion())
        return;
    auto* observer=viewer->GetRegion();
    auto* monster=target->GetRegion();
    if (std::abs(observer->GetRegionX() - monster->GetRegionX()) > 1 ||
        std::abs(observer->GetRegionY() - monster->GetRegionY()) > 1)
        return;

    INT64 frames=0;
    auto* owner=Owner(target, frames);
    std::uint32_t expires=0;
    if (owner)
        expires=target->GetExclusiveOwnerID() ? 0x7fffffff : CGameWorld::GetInstance().GetGameTime() + (frames + GAME_FPS - 1) / GAME_FPS;
    const std::uint32_t body[]{target->GetObjID(), owner ? owner->GetObjID() : 0, expires};
    CCliMessageHandler::GetInstance().DoWsAppearance(viewer, OwnerPacket, reinterpret_cast<const char*>(body), sizeof(body), FALSE);
}

void UpdateSelectedOwner(CCharacter* target)
{
    if (!IsOwnedMonster(target) || !target->GetRegion())
        return;
    auto visitRegion=[target](CRegion* region) {
        auto visitRole=[target](CRole* role) {
            if (role->GetFocusID() == target->GetObjID())
                SendOwner(role, target);
            return TRUE;
        };
        return region->TraverseRole(visitRole);
    };
    target->GetRegion()->Traverse9Region(visitRegion);
}
}
