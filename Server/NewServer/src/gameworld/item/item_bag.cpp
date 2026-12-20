#include "ws_rune_weapon_support.h"
#include "ws_rune_scope_policy.h"
#include "ws_privilege_runtime.h"
#include "title.h"
#include "ws_weapon_upgrade_points.h"
#include "modifier_file_def.h"
#include "modifier_file_def.h"
#include "modifier_file_def.h"
#include "ws_portable_repair_policy.h"
#include "ws_auto_supply.h"
#include "ws_appearance_runtime.h"
#include "ws_weapon_craft_policy.h"
#include "ws_rune_presets.h"
#include "stdafx.h"
#include "team.h"
#include "ws_brother.h"
#include "ws_wushuang_runtime.h"
#include "ws_strengthen_runtime.h"
#include "ws_strengthen_policy.h"
#include "ws_wushuang_materials.h"
#include "ws_dragon_effects.h"
#include "ws_user_feedback.h"
#include "guild_mgr.h"
#include "gs_guild.h"
#include <set>
#include "ws_weapon_upgrade_policy.h"
#include "ws_weapon_upgrade_rates.h"
#include "ws_bicheng_policy.h"
#include "ws_wargear_policy.h"
#include "ws_client_services_policy.h"
#include <array>
#include "ws_commerce_message.h"
#include "mail_def.h"
#include "item_bag.h"
#include "ws_catalog_item_bundles.h"
namespace cqyh::rift::guild_week {int Node();}
#include "item_quantity_policy.h"
#include "rogue_stealth_policy.h"

#include "server_config.h"

#include "item_mgr.h"
#include "aura_instance.h"
#include "message_handler.h"
#include "ws_cut_pill.h"
#include "ws_boss_rewards.h"
#include "ws_starter_weapon.h"
#include "robot_message_handler.h"
#include "role.h"
#include "spell_config.h"
#include "spell.h"
#include "gameworld/game_world.h"
#include "refine_data.h"
#include "set_data.h"
#include "script_mgr.h"
#include "statistic.h"
#include "soul_data.h"
#include "rune_data.h"
#include "decompose_data.h"
#include "compose_data.h"
#include "drop_generator.h"
#include "game_world_config.h"
#include <algorithm>
#include "attribute_data.h"
#include "pk_drop_count_data.h"
#include "pk_drop_rate_data.h"
#include "adventure.h"
#include "modifier_tree.h"
#include "level_data.h"
#include "money_data.h"
#include "activity_reward_data.h"
#include "scene_data.h"
#include <functional>
#include "mail_template_data.h"
#include "character.h"
#include "black_market_data.h"
#include "gamble_data.h"
#include "ws_rune_material_policy.h"
#include "ws_achievement_conditions.h"
#include <cstdlib>
#include <cstring>
#include <unordered_map>

namespace {
struct WarehouseMoveBurst {
    INT64 lastFrame;
    bool needsRefresh;
};
// World-thread state only. No changes to CItemBag layout or saved role data.
std::unordered_map<const CItemBag*, WarehouseMoveBurst>& WarehouseMoveBursts() {
    static std::unordered_map<const CItemBag*, WarehouseMoveBurst> bursts;
    return bursts;
}
constexpr INT64 WarehouseQuietFrames = 4;

bool WsWeaponUpgradeSucceeds(const ItemInfo& info,UINT32 referenceFactor) {
    cqyh::weapon_upgrade_rates::Settings settings;
    if(FILE* file=fopen("commonconfig/setting/ws_weapon_upgrade_rates.txt","rb")) {
        char text[4097];const size_t size=fread(text,1,sizeof(text),file);const bool failed=ferror(file)!=0;fclose(file);
        if(failed||!cqyh::weapon_upgrade_rates::Parse(std::string_view(text,size),settings))
            WRN("Invalid ws_weapon_upgrade_rates.txt; using reference weapon-upgrade chance");
    }
    const int points=cqyh::weapon_points::Total(info);
    const int rate=cqyh::weapon_upgrade_rates::Percent(settings,points);
    return rate>=0?cqyh::weapon_upgrade_rates::Wins(rate,g_Random(100)):g_Random(130)<referenceFactor;
}
bool IsGeneralBag(UINT8 container) { return container==CONSLOT_DEFAULT || container==CONSLOT_RESOURCE; }
// Opt-in selection is limited to one role or explicitly owned probe accounts.
bool TraceWalletRole(CRole* owner) {
    if (!owner) return false;
    const char* selected = std::getenv("CQYH_WALLET_TRACE_ROLE");
    if (!selected || !*selected) return false;
    if (std::strcmp(selected, "owned-tests") == 0) {
        const char* user = owner->GetUserName();
        return user && (std::strncmp(user, "wsflow_", 7) == 0 || std::strncmp(user, "wschain_", 8) == 0);
    }
    char* end = NULL;
    const unsigned long parsed = std::strtoul(selected, &end, 10);
    return end && *end == 0 && parsed == owner->GetObjID();
}
}


//////////////////////////////////////////////////////////////////////////
//public:

template <typename T>
T _Min(T t1, T t2)
{
    return t1 < t2 ? t1 : t2;
}

CItemBag::CItemBag()
{
    m_randomize_item = NULL;
    m_WeaponItem = NULL;
    m_pOwner = NULL;
    m_pWeaponAura = NULL;
    m_pArmorAura = NULL;
    m_pBagAura = NULL;
    Clear();
}

void CItemBag::Clear()
{
#ifndef _ROBOT
    WarehouseMoveBursts().erase(this);
#endif
    WsClearRunePending();
    WsClearExcellentRefine();
    memset(m_refine_levels, 0, sizeof(m_refine_levels));

    for (INT32 i = 0; i < CONSLOT_COUNT; i++)
    {
        m_con_sizes[i] = INIT_CONTAINER_SIZE[i];
    }

    for (UINT16 i = 0; i < CONSLOT_COUNT; i++)
    {
        Container& container = m_cons[i];
        for (ConIt it = container.begin(); it != container.end(); ++it)
        {
            BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(it->second);
            LOG_CHECK_ERROR(bItemRet);
        }
        container.clear();
    }

    for (INT32 i = 0; i < MONEYTYPE_COUNT; i++)
    {
        m_moneys[i] = 0;
        m_moneys_limit[i] = MAX_MONEY;
        m_moneys_daily_earned[i] = 0;
        m_moneys_daily_earned_limit[i] = 0;
        m_moneys_daily_used[i] = 0;
        m_moneys_daily_used_limit[i] = 0;
        m_moneys_weekly_earned[i] = 0;
        m_moneys_weekly_earned_limit[i] = 0;
        m_moneys_weekly_used[i] = 0;
        m_moneys_weekly_used_limit[i] = 0;
    }
    m_use_moneytype01_only = 1;
    m_gold_pool = 1000;

    for (std::list<Item*>::iterator it = m_soldlist.begin(); it != m_soldlist.end(); ++it)
    {
        BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(*it);
        LOG_CHECK_ERROR(bItemRet);
    }
    m_soldlist.clear();

    m_dwLastOrganizeTime = 0;

    _ClearRandomizeItem();

    m_dwFirstDeathTime = 0;
    m_dwDeathCountFromFirst = 0;
    m_dwLastDeathTime = 0;

    if (m_WeaponItem)
    {
        BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(m_WeaponItem);
        LOG_CHECK_ERROR(bItemRet);
        m_WeaponItem = NULL;
    }
    m_dwWeaponLevelUpStartTime = 0;
    m_nWeaponDur = 0;
    m_nWeaponPhy = 0;
    m_nWeaponMag = 0;
    m_nWeaponTao = 0;
    m_byMailNotified = 0;

    m_pWeaponAura = NULL;
    m_pArmorAura = NULL;
    m_pBagAura = NULL;

    m_black_market_limit_map.clear();
    m_black_market_cooldown_map.clear();

    m_nExpBottleTimes = 0;
}

void CItemBag::SetOwner(CRole* role)
{
    m_pOwner = role;
}

CRole* CItemBag::GetOwner()
{
    return m_pOwner;
}

BOOL CItemBag::MainLoop()
{
    BOOL check_hp = FALSE;
    BOOL check_mp = FALSE;
    BOOL item_change = FALSE;

#ifndef _ROBOT
    auto& bursts = WarehouseMoveBursts();
    const auto burst = bursts.find(this);
    if (burst != bursts.end() &&
        CGameWorld::GetInstance().GetGameFrame() - burst->second.lastFrame >= WarehouseQuietFrames)
    {
        const bool refresh = burst->second.needsRefresh;
        bursts.erase(burst);
        if (refresh)
            CCliMessageHandler::GetInstance().DoSyncItemBag(m_pOwner);
    }
#endif

    // OnSecond invokes this once per second. One shared durability budget
    // prevents HP and MP restoration from spending the same last point twice.
    Item* item=GetWargear();
    if(item){
        auto effect=cqyh::wargear::Data(item->m_pTemplate->m_nTemplateID);
        if(item->m_pTemplate->m_byType==ITEMTYPE_RECOVER){
            const int sub=item->m_pTemplate->m_bySubType;
            effect.hp=(sub==ITEMSUBTYPE_RECOVER_HP||sub==ITEMSUBTYPE_RECOVER_HPMP)?10:0;
            effect.mp=(sub==ITEMSUBTYPE_RECOVER_MP||sub==ITEMSUBTYPE_RECOVER_HPMP)?10:0;
        }
        const int hp=cqyh::wargear::Recovery(effect.hp,m_pOwner->GetAttr(catMaxHp)-m_pOwner->GetHp(),item->m_iteminfo.m_nCurDur);
        const int mp=cqyh::wargear::Recovery(effect.mp,m_pOwner->GetAttr(catMaxMp)-m_pOwner->GetMp(),item->m_iteminfo.m_nCurDur-hp);
        if(hp)m_pOwner->ChangeHp(hp,0);
        if(mp)m_pOwner->ChangeMp(mp);
        if(hp+mp)ConsumeWargearDur(hp+mp);
    }

    // Check whether a weapon upgrade is in progress
    if (m_WeaponItem && !m_byMailNotified &&
        CGameWorld::GetInstance().GetGameTime() - m_dwWeaponLevelUpStartTime >= WEAPON_LEVEL_UP_TIME)
    {
        m_pOwner->SendMail(m_pOwner->GetObjID(), mtiWeaponLevelUpFinish);
        m_byMailNotified = 1;
    }

    return TRUE;

Exit0:
    return FALSE;
}

void CItemBag::UpdateMoneyLimits()
{
    const ROLE_LEVEL_DATA* level_data = CDataManager<ROLE_LEVEL_DATA>::GetInstance().GetData(m_pOwner->GetLevel());
    LOG_PROCESS_ERROR(level_data);

    for (INT32 i = MONEYTYPE_01; i < MONEYTYPE_COUNT; i++)
    {
        const MONEY_DATA* money_data = CDataManager<MONEY_DATA>::GetInstance().GetData(i);
        LOG_CHECK_ERROR(money_data);

        if (money_data)
        {
            if (money_data->m_nTotalLimit > 0)
                m_moneys_limit[i] = money_data->m_nTotalLimit;
            else
                m_moneys_limit[i] = MAX_MONEY;

            m_moneys_daily_earned_limit[i] = money_data->m_nDailyEarnLimit;
            m_moneys_daily_used_limit[i] = money_data->m_nDailyUseLimit;
            m_moneys_weekly_earned_limit[i] = money_data->m_nWeeklyEarnLimit;
            m_moneys_weekly_used_limit[i] = money_data->m_nWeeklyUseLimit;
        }
        else
        {
            m_moneys_limit[i] = MAX_MONEY;
            m_moneys_daily_earned_limit[i] = 0;
            m_moneys_daily_used_limit[i] = 0;
            m_moneys_weekly_earned_limit[i] = 0;
            m_moneys_weekly_used_limit[i] = 0;
        }
    }

    UpdateMoneytype01DailyUsedLimit();

    m_moneys_daily_earned_limit[MONEYTYPE_02] = level_data->m_nMoneyType02DailyEarnLimit;

    m_moneys_limit[MONEYTYPE_BF] = level_data->m_nMoneyTypeBFTotalLimit;
    m_moneys_weekly_earned_limit[MONEYTYPE_BF] = level_data->m_nMoneyTypeBFWeeklyEarnLimit;

    m_moneys_limit[MONEYTYPE_ARENA] = level_data->m_nMoneyTypeArenaTotalLimit;
    m_moneys_weekly_earned_limit[MONEYTYPE_ARENA] = level_data->m_nMoneyTypeArenaWeeklyEarnLimit;

    for (INT32 i = MONEYTYPE_01; i < MONEYTYPE_COUNT; i++)
    {
        if (m_moneys_limit[i] == 0)
            m_moneys_limit[i] = MAX_MONEY;
    }

Exit0:
    return;
}

void CItemBag::UpdateMoneytype01DailyUsedLimit()
{
    INT64 level_basic, activity_reward_percent, vip_percent;

    const ACTIVITY_REWARD_DATA* reward_data = NULL;
    const ROLE_LEVEL_DATA* level_data = CDataManager<ROLE_LEVEL_DATA>::GetInstance().GetData(m_pOwner->GetLevel());

    for (INT32 nIndex = 31; nIndex >= 0; nIndex--)
    {
        reward_data = CDataManager<ACTIVITY_REWARD_DATA>::GetInstance().GetData(nIndex);
        if (reward_data && reward_data->nActivityValue <= m_pOwner->GetActivity())
        {
            break;
        }
    }

    LOG_PROCESS_ERROR(level_data);
    LOG_PROCESS_ERROR(reward_data);

    level_basic = level_data->m_nMoneyType01DailyUseLimit;
    activity_reward_percent = reward_data->nMoneytype01DailyUseLimit * 100;
    vip_percent = g_GWConfig.VIPData[m_pOwner->GetVIPLevel()].nDailyUseMoneyType01Percent;

    m_moneys_daily_used_limit[MONEYTYPE_01] = (INT32)(level_basic * (RATE_MAX + activity_reward_percent + vip_percent) / RATE_MAX);

Exit0:
    return;
}

void CItemBag::UpdateDaily()
{
    memset(m_moneys_daily_earned, 0, sizeof(m_moneys_daily_earned));
    memset(m_moneys_daily_used, 0, sizeof(m_moneys_daily_used));
    m_nExpBottleTimes = 0;
}

void CItemBag::UpdateWeekly()
{
    memset(m_moneys_weekly_earned, 0, sizeof(m_moneys_weekly_earned));
    memset(m_moneys_weekly_used, 0, sizeof(m_moneys_weekly_used));
}

void CItemBag::GetRefineLevels(UINT16 levels[])
{
    memcpy(levels, m_refine_levels, sizeof(m_refine_levels));
}

void CItemBag::GetContainerSizes(UINT8 sizes[])
{
    memcpy(sizes, m_con_sizes, sizeof(m_con_sizes));
}

void CItemBag::Begin()
{
    m_allitem.clear();
    for (INT32 i = 0; i < CONSLOT_COUNT; i++)
    {
        const Container& con = m_cons[i];
        for (Container::const_iterator it = con.begin(); it != con.end(); ++it)
        {
            m_allitem.push_back(it->second);
        }
    }
}

const Item* CItemBag::Next()
{
    if (m_allitem.empty())
        return NULL;

    const Item* item = m_allitem.front();
    m_allitem.pop_front();
    return item;
}

void CItemBag::Begin(UINT8 conslot)
{
    m_allitem.clear();
    LOG_PROCESS_ERROR(conslot >= 0 && conslot < CONSLOT_COUNT);

    for (Container::const_iterator it = m_cons[conslot].begin(); it != m_cons[conslot].end(); ++it)
    {
        m_allitem.push_back(it->second);
    }

    return;
Exit0:
    return;
}

const Item* CItemBag::Next(UINT8 conslot)
{
    const Item* item = nullptr;
    LOG_PROCESS_ERROR(conslot >= 0 && conslot < CONSLOT_COUNT);

    if (m_allitem.empty())
        return NULL;

    item = m_allitem.front();
    m_allitem.pop_front();
    return item;
Exit0:
    return NULL;
}

INT32 CItemBag::AddItem(Item* item, EItemLog reason, UINT64 userdefine)
{
    INT32 nResult = errItemUnknown;

    LOG_PROCESS_ERROR_RET_CODE(item, errItemUnknown);
    LOG_PROCESS_ERROR_RET_CODE(item->m_pTemplate, errItemUnknown);

    return AddItemToContainer(item, CONSLOT_DEFAULT, reason, userdefine);

Exit0:
    return nResult;
}

INT32 CItemBag::AddItem(INT32 itemid, INT32 itemcount, EItemLog reason, UINT64 userdefine, BOOL forcebinded)
{
    INT32 nResult = errItemUnknown;

    Item* item = CItemMgr::GetInstance().GenerateItem(itemid, itemcount);
    LOG_PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(item->m_pTemplate);

    // Shop items do not receive random attributes
    if (reason == ITEMLOG_SHOP && item->m_pTemplate->m_byType == ITEMTYPE_EQUIP)
    {
        for (INT32 i = 0; i < MAX_RANDOM_ATTR_COUNT; i++)
        {
            item->m_iteminfo.m_wRandomAttrID[i] = 0;
        }
    }

    if (forcebinded)
        item->m_iteminfo.m_byBindType = BINDTYPE_BINDED;

    nResult = AddItem(item, reason, userdefine);
    if (nResult != errSuccess)
    {
        BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(item);
        LOG_CHECK_ERROR(bItemRet);
    }

Exit0:
    return nResult;
}

INT32 CItemBag::AddItemToDefaultCon(Item* item, UINT8 conslot, UINT8 itemslot, EItemLog reason)
{
    INT32   nResult = errItemUnknown;
    BOOL    delete_item = FALSE;
    Item* pOldItem = NULL;

    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(CONSLOT_DEFAULT == conslot, errItemInvalidPos);

    pOldItem = GetItem(conslot, itemslot);
    LOG_PROCESS_ERROR_RET_CODE(pOldItem == NULL, errItemInvalidPos);

    m_cons[conslot].insert(Container::value_type(itemslot, item));
    item->SetPos(conslot, itemslot);
#ifndef _ROBOT
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);

    if (item->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLLogItem(
            m_pOwner->GetObjID(),
            m_pOwner->GetServerGroup(),
            item->m_iteminfo.m_llGuid,
            item->m_pTemplate->m_nTemplateID,
            item->m_pTemplate->m_byDurType == DURTYPE_STACK ? item->m_iteminfo.m_nCurDur : 1,
            reason,
            ITEMACTION_INC,
            0);
    }

    if (item->m_pTemplate->m_byStat)
    {
        CCliMessageHandler::GetInstance().DoDLStatItem(
            m_pOwner->GetServerGroup(),
            item->m_pTemplate->m_nTemplateID,
            item->m_pTemplate->m_byDurType == DURTYPE_STACK ? item->m_iteminfo.m_nCurDur : 1,
            1);
    }
#endif // _ROBOT

    return errSuccess;
Exit0:
    return nResult;
}

#include "ws_holy_stone.h"
#include "ws_holy_policy.h"
namespace cqyh::holy_stone {
static int WornLevel(CRole* r){
    if(!r||!r->GetItemBag())return 0;
    auto* weapon=r->GetItemBag()->GetItem(CONSLOT_EQUIPPED,NES_MAIN_HAND);
    if(!weapon||!weapon->m_bAttrEffective)return 0;
    const auto& info=weapon->m_iteminfo;
    return Level(info.m_nTemplateID,info.m_dwSocketCombination);
}
int Min(CRole* r){return Stats[WornLevel(r)].low;}
int Max(CRole* r){return Stats[WornLevel(r)].high;}
}

INT32 CItemBag::UseItem(UINT8 conslot, UINT8 itemslot)
{
#ifdef _ROBOT
    INT32 nRetCode = CRobotMessageHandler::GetInstance().DoUseItem(m_pOwner, conslot, itemslot);
    LOG_CHECK_ERROR(nRetCode);
    return errSuccess;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    ConIt it;
    Item* item = NULL;

    LOG_PROCESS_ERROR(IsGeneralBag(conslot));
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_DIE, errItemRoleDead);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    m_pOwner->GetTrade()->CancelInvitation();
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    //LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->IsFreeMode(), errFreeMode);    // Default code; check below

    it = m_cons[conslot].find(itemslot);
    if (it == m_cons[conslot].end())
        return errItemNotFound;

    item = it->second;

    if (m_pOwner->GetSceneTempID() == 129 && item && item->m_pTemplate)
    {
        switch (item->m_pTemplate->m_nTemplateID)
        {
        case 2326: case 2396: case 80001: case 80004: case 80005: case 80006:
        case 80007: case 80008: case 80009: case 80012: case 80201: case 80202:
        case 80203: case 80204: case 80205: case 80210: case 80211: case 111110:
            return errItemCannotUse;
        }
    }

    // Additional code (temporarily disabled): when time cards are enabled, do not check m_bFreeMode when using a time card item
    //if (g_ServerConfig.MS.bCustomGameTimeCardEnable == TRUE &&
    //    m_pOwner->GetLevel() > g_ServerConfig.MS.nCustomFreeRoleLevel && 
    //    CheckTemplateIDIsTimeCard(item->m_pTemplate->m_nTemplateID) == FALSE)
    //{
    //    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->IsFreeMode(), errFreeMode);
    //}

    if (!_Satisfied(m_pOwner, item)){
        if(item->m_iteminfo.m_nTemplateID>=39501 && item->m_iteminfo.m_nTemplateID<=39526 && m_pOwner->GetLevel()<30){
            m_pOwner->Say(m_pOwner->GetObjID(),cltTvShow,reinterpret_cast<const char*>(u8"角色达到30级后才可激活幻翼。"));
            return errItemNoConsumeUse;
        }
        return errItemUnsatisfied;
    }

    // This consumable operates on the equipped weapon, not its own spell or
    // the last NPC selection. Ineligible weapons must never consume it or
    // acquire cooldown, including when a previous use is still cooling down.
    if(item->m_pTemplate->m_nTemplateID==91208){
        const Item* weapon=GetItem(CONSLOT_EQUIPPED,NES_MAIN_HAND);
        if(!weapon||weapon->m_pTemplate->m_byType!=ITEMTYPE_EQUIP
            ||weapon->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_WEAPON
            ||!cqyh::rune_presets::Tagged(weapon->m_iteminfo.m_wRune[4]))
            return errItemUnsatisfied;
        const auto* equip=static_cast<const EQUIP_DATA*>(weapon->m_pTemplate);
        if(!WsRuneWeaponSupport::Allows(weapon->m_iteminfo.m_nTemplateID,m_pOwner->GetClass(),equip->m_byRequireClass,equip->m_dwSecondRuneCostMax)||item->m_iteminfo.m_nCurDur<=0)return errItemUnsatisfied;
    }

    if (item->m_pTemplate->m_nSelfCoolDown > 0 &&
        !m_pOwner->GetCoolDown().CheckReady(MakeCoolDownID(COOLDOWN_ITEM, item->m_pTemplate->m_nTemplateID)))
        return errItemNotReady;

    if (item->m_pTemplate->m_nCdGrpCount > 0)
    {
        for (INT32 i = 0; i < item->m_pTemplate->m_nCdGrpCount; i++)
        {
            if (!m_pOwner->GetCoolDown().CheckReady(MakeCoolDownID(COOLDOWN_GROUP, item->m_pTemplate->m_CdGrp[i].m_nCdGrpID)))
                return errItemNotReady;
        }
    }

    if ((item->m_pTemplate->m_byUseInCombat == ITEMCOMBAT_IN && m_pOwner->GetFlag().CheckFlag(cfInCombat) == FALSE) ||
        (item->m_pTemplate->m_byUseInCombat == ITEMCOMBAT_OUT && m_pOwner->GetFlag().CheckFlag(cfInCombat) == TRUE))
        return errItemWrongCombatState;

    if (m_pOwner->GetScene() && m_pOwner->GetScene()->GetSceneData()->nType == estArena)
    {
        LOG_PROCESS_ERROR_RET_CODE(item->m_pTemplate->m_byUseInArena, errItemCannotUseInArena);
    }

    // BangYuan bag denominations are displayed in whole ingots. A reduced
    // or capped AddMoney can return success, so preflight the full amount.
    if(const int credit=cqyh::boss_rewards::BagCredit(item->m_pTemplate->m_nTemplateID)) {
        if(item->m_pTemplate->m_byDurType!=DURTYPE_STACK || item->m_iteminfo.m_nCurDur<=0 ||
           m_pOwner->GetState()!=rsPlaying || m_pOwner->IsLoading())return errItemCannotUse;
        const int id=MONEYTYPE_04;
        const INT64 before=GetMoneyInfo(id);
        if(before<0 || credit>m_moneys_limit[id]-before) {
            m_pOwner->Say(m_pOwner->GetObjID(),cltTvShow,cqyh::boss_rewards::U(u8"打开后将超过元宝上限，元宝袋已保留。"));
            return errItemNoConsumeUse;
        }
        if(m_pOwner->GetFcmState()!=fcmsFull)return errItemCannotUse;
        if(m_moneys_daily_earned_limit[id]>0 && INT64(m_moneys_daily_earned[id])+credit>m_moneys_daily_earned_limit[id])
            return errItemDailyMoneyExceeded;
        if(m_moneys_weekly_earned_limit[id]>0 && INT64(m_moneys_weekly_earned[id])+credit>m_moneys_weekly_earned_limit[id])
            return errItemWeekMoneyExceeded;
        const auto result=AddMoney(id,credit,MONEYLOG_PACKAGE,0);
        if(result!=errSuccess)return result;
        _OnUseItemSuccess(conslot,itemslot,item);
        UINT32 balance=UINT32(GetMoneyInfo(id));
        CCliMessageHandler::GetInstance().DoCommerceNotify(m_pOwner,657,&balance,sizeof(balance));
        CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
        char tip[96]{};
        snprintf(tip,sizeof(tip),cqyh::boss_rewards::U(u8"打开元宝袋，获得 %d 元宝。"),credit/cqyh::privilege_price::WalletUnitsPerYuanbao);
        m_pOwner->Say(m_pOwner->GetObjID(),cltTvShow,tip);
        return errSuccess;
    }

    if(item->m_pTemplate->m_nTemplateID==cqyh::cut_pill::ItemId){
        const int left=cqyh::cut_pill::Extend(m_pOwner->GetVariable(cqyh::cut_pill::Slot));
        if(!left || !IsGeneralBag(conslot) || item->m_pTemplate->m_byDurType!=DURTYPE_STACK ||
           item->m_iteminfo.m_nCurDur<=0 || m_pOwner->GetState()!=rsPlaying || m_pOwner->IsLoading())
            return errItemCannotUse;
        _OnUseItemSuccess(conslot,itemslot,item);
        m_pOwner->SetVariable(cqyh::cut_pill::Slot,left);
        CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
        cqyh::cut_pill::Notify(m_pOwner,left);
        return errSuccess;
    }
    {
#include "ws_isles_item.inc"
#include "ws_brother_wine.inc"
        int appearanceResult=errItemCannotUse;
        bool consumed=false;
        if(cqyh::appearance::UseCouture(m_pOwner,item->m_pTemplate->m_nTemplateID,conslot,itemslot,item->m_iteminfo.m_llGuid,appearanceResult,consumed)){
            if(consumed){
                if(item->m_pTemplate->m_byDurType==DURTYPE_NONE)
                    DeleteItemPos(conslot,itemslot,1,ITEMLOG_USE_ITEM,0);
                else _OnUseItemSuccess(conslot,itemslot,item);
                CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
            }
            return appearanceResult;
        }
        if(cqyh::appearance::ActivateItem(m_pOwner,item->m_pTemplate->m_nTemplateID,appearanceResult)){
            if(appearanceResult==errSuccess){
                _OnUseItemSuccess(conslot,itemslot,item);
                CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
            }
            return appearanceResult;
        }
    }

    if(item->m_pTemplate->m_byType==ITEMTYPE_EQUIP&&item->m_pTemplate->m_bySubType==ITEMSUBTYPE_EQUIP_OFFHAND){
        if(!IsGeneralBag(conslot))return errItemCannotUse;
        return MoveItem(conslot,itemslot,CONSLOT_RECOVER,0);
    }

    if(item->m_pTemplate->m_nTemplateID==91208){
        Item* weapon=GetItem(CONSLOT_EQUIPPED,NES_MAIN_HAND);
        const int target=1-static_cast<int>(cqyh::rune_presets::Active(weapon->m_iteminfo.m_wRune[4]));
        const int result=WsSwitchRunePreset(CONSLOT_EQUIPPED,NES_MAIN_HAND,target);
        if(result!=errSuccess)return result;
        _OnUseItemSuccess(conslot,itemslot,item);
        return errSuccess;
    }

    // Client OnUseIncreaseHoly. Do not dispatch this consumable to the
    // generic Lua fallback, whose native failure code is a different WS message.
    if(item->m_iteminfo.m_nTemplateID==111114){
        using namespace cqyh::holy_stone;
        auto& h=CCliMessageHandler::GetInstance();
        auto tell=[&](const char8_t* text){
            const char* msg=reinterpret_cast<const char*>(text);
            h.DoChatMessage(m_pOwner->GetSessionID(),"",0,m_pOwner->GetObjID(),cltTvShow,msg,static_cast<INT32>(std::strlen(msg)+1));
            return errItemNoConsumeUse;
        };
        auto* weapon=GetItem(CONSLOT_EQUIPPED,NES_MAIN_HAND);
        if(!weapon||!weapon->m_pTemplate||weapon->m_pTemplate->m_byType!=ITEMTYPE_EQUIP||
           weapon->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_WEAPON)
            return tell(u8"请装备武器后再使用神圣石。");
        auto& info=weapon->m_iteminfo;
        const int cap=Cap(info.m_nTemplateID);
        if(!cap)return tell(u8"当前武器无法增加神圣伤害，未消耗神圣石。");
        const int lv=cqyh::holy_stone::Level(info.m_nTemplateID,info.m_dwSocketCombination);
        if(lv>=cap)return tell(u8"当前武器的神圣伤害已达上限，未消耗神圣石。");
        if((!lv&&(info.m_dwSocketCombination&~Colors))||item->m_iteminfo.m_nCurDur<=0||
           item->m_pTemplate->m_byDurType!=DURTYPE_STACK)
            return tell(u8"当前物品状态异常，未消耗神圣石。");
        const bool success=g_Random(100)<5;
        if(success)info.m_dwSocketCombination=(info.m_dwSocketCombination&Colors)|((0x80u+lv+1u)<<24);
        _OnUseItemSuccess(conslot,itemslot,item);
        if(success){
            h.DoSendItemChange(m_pOwner,weapon);
            h.DoTalentAttributes(m_pOwner);
            h.DoSyncRolePow(m_pOwner,m_pOwner);
        }
        h.DoSaveRole(m_pOwner,FALSE);
        tell(success?u8"升级成功！当前武器的神圣伤害提升！":u8"使用神圣石，武器神圣伤害没有变化。");
        return errSuccess;
    }

    // Native 46020 is a guild blessing. Keep the holy-water marker isolated;
    // Gate translates its client presentation without changing guild effects.
    if (item->m_pTemplate->m_nTemplateID == 720)
    {
        if (m_pOwner->GetClass() != clsMage) return errItemUnsatisfied;
        if (m_pOwner->GetFirstAura(65020)) return errItemNotReady;
        auto* aura = CSpellConfig::GetInstance().FindAuraTemplate(65020);
        if (!aura) return errAuraConfigError;
        if (!m_pOwner->AppendAura(aura, m_pOwner, m_pOwner->GetObjID(), nullptr,
                                  CONVERT_TIME(1800000), 1, 4602, 0))
            return errItemCannotUse;
        _OnUseItemSuccess(conslot, itemslot, item);
        return errSuccess;
    }

    // Exact privilege reward IDs: reserve empty slots and allocate all outputs
    // before delivery. No merges; any delivery failure rolls back this box only.
    {
    const int giftId=item->m_pTemplate->m_nTemplateID;
    if(giftId==1500716||giftId==1500893||giftId==1500894||giftId==1500895||giftId==1500896||giftId==1500897){
        std::vector<std::pair<int,int>> specs;
        if(giftId==1500716){static const int pool[]={1700015,701,702,703,704,705,706,707,708,721,722,723,724,725,801};specs.emplace_back(pool[g_Random(sizeof(pool)/sizeof(pool[0]))],1);}
        if(giftId==1500893){for(int i=0;i<8;++i)specs.emplace_back(383,1);specs.emplace_back(91184,2);}
        if(giftId==1500894){static const int stones[]={21001,21002,21004,21005,21003,21006,21007};const int cls=m_pOwner->GetClass();if(cls<0||cls>=7)return errItemCannotUse;specs.emplace_back(stones[cls],100);specs.emplace_back(91184,2);}
        if(giftId==1500895){for(int id:{80201,80202,80206})specs.emplace_back(id,1);specs.emplace_back(91184,2);}
        if(giftId==1500896){static const int pool[]={10820,10320,10110,10620,10720};for(int n=1+g_Random(2);n>0;--n)specs.emplace_back(pool[g_Random(5)],1);specs.emplace_back(91184,2);}
        if(giftId==1500897){static const int pool[]={99920017,99920018,99920019,99920045,99930019,99930020,99930021,99930049,99940010,99940012,99940016,99940021,99940038,99920074,99920084,99920204,99930075,99930085,99930095,99940073,99940083,99940093};specs.emplace_back(pool[g_Random(sizeof(pool)/sizeof(pool[0]))],1);}
        std::vector<UINT8> slots;for(int pos=0;pos<m_con_sizes[CONSLOT_DEFAULT]&&slots.size()<specs.size();++pos)if(!GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(pos)))slots.push_back(static_cast<UINT8>(pos));
        if(slots.size()!=specs.size())return errItemBagFull;
        std::vector<Item*> outputs;for(const auto& spec:specs){Item* p=CItemMgr::GetInstance().GenerateItem(spec.first,spec.second);if(!p){for(auto* v:outputs)CItemMgr::GetInstance().DestroyItem(v);return errItemUnknown;}p->m_iteminfo.m_byBindType=BINDTYPE_BINDED;outputs.push_back(p);}
        for(size_t i=0;i<outputs.size();++i){int result=AddItemToDefaultCon(outputs[i],CONSLOT_DEFAULT,slots[i],ITEMLOG_PACKAGE);if(result!=errSuccess){for(size_t j=0;j<i;++j)DeleteItemPos(CONSLOT_DEFAULT,slots[j],specs[j].second,ITEMLOG_PACKAGE,giftId);for(size_t j=i;j<outputs.size();++j)CItemMgr::GetInstance().DestroyItem(outputs[j]);return result;}}
        _OnUseItemSuccess(conslot,itemslot,item);return errSuccess;
    }
    if(giftId==1500898){int result=AddMoney(MONEYTYPE_01,100000,MONEYLOG_PACKAGE,0);if(result!=errSuccess)return result;_OnUseItemSuccess(conslot,itemslot,item);return errSuccess;}
    if(giftId==1600016){m_pOwner->AddExp(5000000,FALSE,FALSE);_OnUseItemSuccess(conslot,itemslot,item);return errSuccess;}
    if(giftId==1410104){
        if(!GetTitleTemplate(cqyh::privilege::kSupremeTitle))return errItemCannotUse;
        const auto now=CGameWorld::GetInstance().GetGameTime();
        auto& titles=m_pOwner->GetTitle();
        const auto& state=m_pOwner->GetWsPrivilege().State();
        bool alreadyActive=state.Active(now)&&state.Current()==cqyh::privilege::kSupremeType;
        for(TITLE* title=titles.First();title;title=titles.Next()){
            if(title->m_nTemplateID==cqyh::privilege::kSupremeTitle&&
                (static_cast<UINT32>(title->m_nExpireTime)==NA_TITLE_EXPIRE_TIME||
                 static_cast<UINT32>(title->m_nExpireTime)>now)){alreadyActive=true;break;}
        }
        if(alreadyActive){
            const char* message=reinterpret_cast<const char*>(u8"已拥有有效的玛法至尊称号或特权，本次未消耗道具。请在称号面板查看或佩戴。");
            CCliMessageHandler::GetInstance().DoSyncTitle(m_pOwner);
            CCliMessageHandler::GetInstance().DoChatMessage(m_pOwner->GetSessionID(),"",0,m_pOwner->GetObjID(),cltTvShow,message,static_cast<INT32>(std::strlen(message)+1));
            return errItemCannotUse;
        }
        if(!titles.SetTitleExpiry(cqyh::privilege::kSupremeTitle,now+7u*86400u))return errItemCannotUse;
        _OnUseItemSuccess(conslot,itemslot,item);
        CCliMessageHandler::GetInstance().DoSyncTitle(m_pOwner);
        CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
        const char* message=reinterpret_cast<const char*>(u8"玛法至尊称号已激活，有效期7天。可在称号面板查看或佩戴。");
        CCliMessageHandler::GetInstance().DoChatMessage(m_pOwner->GetSessionID(),"",0,m_pOwner->GetObjID(),cltTvShow,message,static_cast<INT32>(std::strlen(message)+1));
        return errSuccess;
    }
    }
    if (item->m_pTemplate->m_nTemplateID == 91184 || item->m_pTemplate->m_nTemplateID == 91211)
    {
        const int auraId=item->m_pTemplate->m_nTemplateID==91211?2529:2527;
        if (m_pOwner->GetFirstAura(auraId)) return errItemNotReady;
        auto* aura = CSpellConfig::GetInstance().FindAuraTemplate(auraId);
        if (!aura) return errAuraConfigError;
        if (!m_pOwner->AppendAura(aura,m_pOwner,m_pOwner->GetObjID(),nullptr,0,0,0,0))
            return errAuraAppendFailed;
        _OnUseItemSuccess(conslot, itemslot, item);
        return errSuccess;
    }

#include "ws_catalog_item_use.inc"
    if(const auto* book=cqyh::strengthen::ByBook(item->m_pTemplate->m_nTemplateID)){
        const int result=cqyh::strengthen::Learn(m_pOwner,book->book,item->m_pTemplate->m_nSpellID);
        if(result==errSuccess){
            _OnUseItemSuccess(conslot,itemslot,item);
            CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
        }
        return result;
    }
    {int wpResult=errItemCannotUse;
     if(cqyh::wushuang::LearnBook(m_pOwner,item->m_pTemplate->m_nTemplateID,wpResult)){
      if(wpResult==errSuccess){_OnUseItemSuccess(conslot,itemslot,item);CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);}
      return wpResult;
     }}

    // Script
    if ('\0' != item->m_pTemplate->m_szScript[0])
    {
        INT32 nUseItemRtn = errSuccess;
        CLuaScript* poScript = CScriptMgr::GetInstance().FindScript(ITEM_SCRIPT_NAME);
        LOG_PROCESS_ERROR_RET_CODE(poScript, errItemCannotFindScript);

        BOOL bRet = poScript->CallFunction(item->m_pTemplate->m_szScript, "oo:d", item, "Item", m_pOwner, "CRole", &nUseItemRtn);
        LOG_PROCESS_ERROR_RET_CODE(bRet, errItemScriptUseFail);

        if (nUseItemRtn == errSuccess)
        {
            _OnUseItemSuccess(conslot, itemslot, item);
        }
        return nUseItemRtn;
    }

    // Check type
    switch (item->m_pTemplate->m_byType)
    {
    case ITEMTYPE_RECOVER:
        // WS wargear right-click equips the real recovery item; never consumes it.
        if (!IsGeneralBag(conslot)) return errItemCannotUse;
        return MoveItem(conslot, itemslot, CONSLOT_RECOVER, 0);
    case ITEMTYPE_USABLE:
    {
        // Custom code - handle new items
        switch (item->m_pTemplate->m_nTemplateID)
        {
        default:
            break;
        }

        if (item->m_pTemplate->m_nSpellID)
        {
            CSpellTemplate* pSpell = CSpellConfig::GetInstance().FindSpellTemplate(item->m_pTemplate->m_nSpellID, item->m_pTemplate->m_nSpellLevel, 0);
            if (pSpell == NULL)
                return errItemUnknown;
            nResult = m_pOwner->CastInstantSpell(m_pOwner, pSpell, m_pOwner, m_pOwner->GetX(), m_pOwner->GetY(), m_pOwner->GetZ());
            if (nResult == errSuccess)
            {
                _OnUseItemSuccess(conslot, itemslot, item);
            }
            return nResult;
        }
        else
            return errItemUnknown;
        break;
    }
    case ITEMTYPE_SPELLBOOK:
    {
        if (item->m_pTemplate->m_nSpellID)
        {
            nResult = m_pOwner->LearnSpell(item->m_pTemplate->m_nSpellID, item->m_pTemplate->m_nSpellLevel, TRUE);
            if (nResult == errSuccess)
            {
                _OnUseItemSuccess(conslot, itemslot, item);
            }
            return nResult;
        }
        else
            return errItemUnknown;
        break;
    }
    case ITEMTYPE_MATERIAL:
    {
        if (item->m_pTemplate->m_bySubType == ITEMSUBTYPE_MATERIAL_MISC && item->m_pTemplate->m_nDropGroupID)
        {
            BOOL bRet = FALSE;
            INT32 nRetCode = errItemUnknown;

            DropContent content;
            const DROP_GROUP_DATA* drop_group_data = CDropManager::GetInstance().GetData(item->m_pTemplate->m_nDropGroupID);
            LOG_PROCESS_ERROR(drop_group_data);

            bRet = LoseMineDur(USE_MATERIAL_WEAPON_ID);
            PROCESS_ERROR_RET_CODE(bRet, errItemMaterialWeaopn);

            nRetCode = DeleteItemPos(conslot, itemslot, 1, ITEMLOG_MATERIAL, 0);
            PROCESS_ERROR_RET_CODE(nRetCode == errSuccess, nRetCode);

            PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);

            bRet = CDropGenerator::GetInstance().GenerateDropContentFromDropGroupData(m_pOwner->GetServerGroup(), drop_group_data, content);
            if (bRet)
            {
                if (content.m_type == DropContent::DROP_MONEY)
                    nRetCode = AddMoney(content.m_money.moneytype, content.m_money.count, MONEYLOG_MATERIAL, 0);
                else if (content.m_type == DropContent::DROP_ITEM)
                {
                    if (content.m_item->m_pTemplate->m_byType == ITEMTYPE_SOUL)
                    {
                        char szBroadcast[1024];
                        const char* pcszFormat = CGameWorld::GetInstance().GetString(essItemMaterial);
                        LOG_CHECK_ERROR(pcszFormat);

                        if (pcszFormat)
                        {
                            snprintf(szBroadcast, 1024, "<#P0:<#PN:%s>><#P1:<#I:%d>><#T:%s>", m_pOwner->GetName(), content.m_item->m_iteminfo.m_nTemplateID, pcszFormat);
                        }
                        else
                        {
                            strxcpy(szBroadcast, "cannot found essItemMaterial", sizeof(szBroadcast));
                        }
                        m_pOwner->Say(cctGroup, cltTvShow, szBroadcast);
                    }
                    nRetCode = AddItem(content.m_item, ITEMLOG_MATERIAL, 0);
                }

                LOG_CHECK_ERROR(nRetCode == errSuccess);
                if (nRetCode != errSuccess)
                    m_pOwner->ErrorCodeNotify(nRetCode, 0, 0);
            }

            return errSuccess;
        }
        else
            return errItemCannotUse;
        break;
    }
    case ITEMTYPE_DEPOSIT:
    {
        if (item->m_iteminfo.m_nCurDur < item->m_iteminfo.m_nMaxDur)
            return errItemNotFull;

        if (item->m_pTemplate->m_bySubType == ITEMSUBTYPE_DEPOSIT_SOUL)
        {
            nResult = AddMoney(MONEYTYPE_SOUL_PTS, item->m_iteminfo.m_nCurDur, MONEYLOG_INVALID, 0);
            if (nResult == errSuccess)
            {
                _OnUseItemSuccess(conslot, itemslot, item);
            }
            return nResult;
        }
        else if (item->m_pTemplate->m_bySubType == ITEMSUBTYPE_DEPOSIT_EXP)
        {
            PROCESS_ERROR_RET_CODE(m_nExpBottleTimes < MAX_TIMES_EXP_BOTTLE_USE, errItemExpBottleMaxTimes);

            m_pOwner->AddExp(item->m_iteminfo.m_nCurDur, FALSE, FALSE);
            _OnUseItemSuccess(conslot, itemslot, item);
            m_nExpBottleTimes++;
            return errSuccess;
        }
        else
            return errItemUnknown;
        break;
    }
    default:
        return errItemCannotUse;
    }

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::MoveItem(UINT8 srcconslot, UINT8 srcitemslot, UINT8 dstconslot, UINT8 dstitemslot)
{
#ifdef _ROBOT
    INT32 nRetCode = CRobotMessageHandler::GetInstance().DoMoveItem(m_pOwner, srcconslot, srcitemslot, dstconslot, dstitemslot);
    LOG_CHECK_ERROR(nRetCode);
    return errSuccess;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    Item* srcitem = NULL;
    Item* dstitem = NULL;
    if(dstconslot==CONSLOT_EQUIPPED&&dstitemslot==NES_WARGEAR){dstconslot=CONSLOT_RECOVER;dstitemslot=0;}

    if ((srcconslot == CONSLOT_BANK || dstconslot == CONSLOT_BANK) && m_pOwner->GetVIPLevel() < vlLevel1)
    {
        CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
        PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

        nResult = m_pOwner->CanInteract(npc);
        PROCESS_ERROR(nResult == errSuccess);

        LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractBank, errNpcNoSuchFunction);
    }

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    m_pOwner->GetTrade()->CancelInvitation();
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(srcconslot, srcitemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(dstconslot, dstitemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(!_SrcDstSame(srcconslot, srcitemslot, dstconslot, dstitemslot), errItemInvalidPos);

    srcitem = GetItem(srcconslot, srcitemslot);    // Source item
    dstitem = GetItem(dstconslot, dstitemslot);    // Destination item

    // Check whether the source item is null
    if (srcitem == NULL)
    {
        // Auto-use may have consumed the last potion before this move arrived.
        if (srcconslot != dstconslot && IsGeneralBag(srcconslot) && IsGeneralBag(dstconslot))
        {
            auto& client = CCliMessageHandler::GetInstance();
            const BOOL cleared = client.DoSendItemDelete(m_pOwner, srcconslot, srcitemslot);
            if (!cleared || (dstitem && !client.DoSendItemChange(m_pOwner, dstitem)))
                LOG_CHECK_ERROR(client.DoSyncItemBag(m_pOwner));
        }
        return errItemNotFound;
    }

    // Check: source is main bag 1, destination is equipment slots 0
    if (IsGeneralBag(srcconslot) && dstconslot == CONSLOT_EQUIPPED)
    {
        //Equip
        if (srcitem->m_pTemplate->m_byType != ITEMTYPE_EQUIP)
            return errItemTypeMismatch;
        if (!_Satisfied(m_pOwner, srcitem))
            return errItemUnsatisfied;
        if (!_CorrectSlot(srcitem, dstitemslot))
            return errItemEquipMismatch;
        if (srcitem->m_iteminfo.m_dwRoleID && srcitem->m_iteminfo.m_dwRoleID != m_pOwner->GetObjID())
            return errItemOthersSigned;
        if (dstitemslot == NES_MAIN_HAND && srcitem->GetWeight() > m_pOwner->GetAttr(catWeaponWeightLmt))
            return errItemWeaponTooHeavy;
        if (dstitemslot != NES_MAIN_HAND &&
            _GetArmorWeight() - (dstitem ? dstitem->GetWeight() : 0) + srcitem->GetWeight() > m_pOwner->GetAttr(catArmorWeightLmt))
            return errItemArmorTooHeavy;
        if (dstitem && ((const EQUIP_DATA*)dstitem->m_pTemplate)->m_byCannotUnEquip)
            return errItemCannotUnEquip;

        nResult = _MoveItem(srcconslot, srcitemslot, dstconslot, dstitemslot);

        if (nResult == errSuccess)
        {
            if (dstitem && dstitem->m_iteminfo.m_nCurDur > 0)
                dstitem->OnUnEquip(m_pOwner, EquipmentRefineLevel(dstitemslot), m_pOwner->GetClass(), dstitemslot);
            if (srcitem->m_iteminfo.m_nCurDur > 0)
                srcitem->OnEquip(m_pOwner, EquipmentRefineLevel(dstitemslot), m_pOwner->GetClass(), dstitemslot);
#ifndef _ROBOT
            if (dstitemslot == NES_MAIN_HAND)
                cqyh::starter_weapon::Refresh(m_pOwner, true);
#endif

            if (srcitem->m_iteminfo.m_byBindType == BINDTYPE_BOE)
            {
                srcitem->m_iteminfo.m_byBindType = BINDTYPE_BINDED;
                CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, srcitem);
            }
        }

        return nResult;
    }

    // Check: source is equipment slots 0, destination is main bag 1
    if (srcconslot == CONSLOT_EQUIPPED && IsGeneralBag(dstconslot))
    {
        //UnEquip
        if (dstitem && dstitem->m_pTemplate->m_byType != ITEMTYPE_EQUIP)
            return errItemTypeMismatch;
        if (dstitem && !_Satisfied(m_pOwner, dstitem))
            return errItemUnsatisfied;
        if (dstitem && !_CorrectSlot(dstitem, srcitemslot))
            return errItemEquipMismatch;
        if (dstitem && dstitem->m_iteminfo.m_dwRoleID && dstitem->m_iteminfo.m_dwRoleID != m_pOwner->GetObjID())
            return errItemOthersSigned;
        if (dstitem && srcitemslot == NES_MAIN_HAND && dstitem->GetWeight() > m_pOwner->GetAttr(catWeaponWeightLmt))
            return errItemWeaponTooHeavy;
        if (dstitem && srcitemslot != NES_MAIN_HAND &&
            _GetArmorWeight() - srcitem->GetWeight() + dstitem->GetWeight() > m_pOwner->GetAttr(catArmorWeightLmt))
            return errItemArmorTooHeavy;
        if (((const EQUIP_DATA*)srcitem->m_pTemplate)->m_byCannotUnEquip)
            return errItemCannotUnEquip;

        nResult = _MoveItem(srcconslot, srcitemslot, dstconslot, dstitemslot);

        if (nResult == errSuccess)
        {
            if (srcitem->m_iteminfo.m_nCurDur > 0)
                srcitem->OnUnEquip(m_pOwner, EquipmentRefineLevel(srcitemslot), m_pOwner->GetClass(), srcitemslot);
            if (dstitem && dstitem->m_iteminfo.m_nCurDur > 0)
                dstitem->OnEquip(m_pOwner, EquipmentRefineLevel(srcitemslot), m_pOwner->GetClass(), srcitemslot);
#ifndef _ROBOT
            if (srcitemslot == NES_MAIN_HAND)
                cqyh::starter_weapon::Refresh(m_pOwner, true);
#endif

            if (dstitem && dstitem->m_iteminfo.m_byBindType == BINDTYPE_BOE)
            {
                dstitem->m_iteminfo.m_byBindType = BINDTYPE_BINDED;
                CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, dstitem);
            }
        }

        return nResult;
    }

    // Check: source is hero bag 4 or main bag 1, destination is hero equipment slots 3
    if ((srcconslot == CONSLOT_HERO_EQUIPMENT || IsGeneralBag(srcconslot)) && dstconslot == CONSLOT_HERO_EQUIPPED)
    {
        CHero* poHero = m_pOwner->GetHero();
        LOG_PROCESS_ERROR_RET_CODE(poHero, errUnknownError);
        //Equip
        if (srcitem->m_pTemplate->m_byType != ITEMTYPE_EQUIP)
            return errItemTypeMismatch;
        if (!_Satisfied(poHero, srcitem))
            return errItemUnsatisfied;
        if (!_CorrectSlot(srcitem, dstitemslot))
            return errItemEquipMismatch;
        if (srcitem->m_iteminfo.m_dwRoleID && srcitem->m_iteminfo.m_dwRoleID != m_pOwner->GetObjID())
            return errItemOthersSigned;

        nResult = _MoveItem(srcconslot, srcitemslot, dstconslot, dstitemslot);

        if (nResult == errSuccess)
        {
            if (dstitem && dstitem->m_iteminfo.m_nCurDur > 0)
                dstitem->OnUnEquip(poHero, 0, 0, 0);
            if (srcitem->m_iteminfo.m_nCurDur > 0)
                srcitem->OnEquip(poHero, 0, 0, 0);

            if (srcitem->m_iteminfo.m_byBindType == BINDTYPE_BOE)
            {
                srcitem->m_iteminfo.m_byBindType = BINDTYPE_BINDED;
                CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, srcitem);
            }
        }

        return nResult;
    }

    // Check: source is hero equipment slots 3, destination is hero bag 4 or main bag 1
    if (srcconslot == CONSLOT_HERO_EQUIPPED && (dstconslot == CONSLOT_HERO_EQUIPMENT || IsGeneralBag(dstconslot)))
    {
        CHero* poHero = m_pOwner->GetHero();
        LOG_PROCESS_ERROR_RET_CODE(poHero, errUnknownError);

        //UnEquip
        if (dstitem && dstitem->m_pTemplate->m_byType != ITEMTYPE_EQUIP)
            return errItemTypeMismatch;
        if (dstitem && !_Satisfied(poHero, dstitem))
            return errItemUnsatisfied;
        if (dstitem && !_CorrectSlot(dstitem, srcitemslot))
            return errItemEquipMismatch;
        if (dstitem && dstitem->m_iteminfo.m_dwRoleID && dstitem->m_iteminfo.m_dwRoleID != m_pOwner->GetObjID())
            return errItemOthersSigned;

        nResult = _MoveItem(srcconslot, srcitemslot, dstconslot, dstitemslot);

        if (nResult == errSuccess)
        {
            if (srcitem->m_iteminfo.m_nCurDur > 0)
                srcitem->OnUnEquip(poHero, 0, 0, 0);
            if (dstitem && dstitem->m_iteminfo.m_nCurDur > 0)
                dstitem->OnEquip(poHero, 0, 0, 0);

            if (dstitem && dstitem->m_iteminfo.m_byBindType == BINDTYPE_BOE)
            {
                dstitem->m_iteminfo.m_byBindType = BINDTYPE_BINDED;
                CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, dstitem);
            }
        }

        return nResult;
    }

    // Check: source and destination are equipment slots 0
    if (srcconslot == CONSLOT_EQUIPPED && dstconslot == CONSLOT_EQUIPPED)
    {
        //Swap Equip
        if (!_CorrectSlot(srcitem, dstitemslot))
            return errItemEquipMismatch;
        if (dstitem && !_CorrectSlot(dstitem, srcitemslot))
            return errItemEquipMismatch;

        return _MoveItem(srcconslot, srcitemslot, dstconslot, dstitemslot);
    }

    // Check: source is main bag 1, destination is stored-value slots 5
    if (IsGeneralBag(srcconslot) && dstconslot == CONSLOT_DEPOSIT)
    {
        if (!_CorrectDepositSlot(srcitem, dstitemslot))
            return errItemTypeMismatch;

        if (srcitem->m_iteminfo.m_nCurDur >= srcitem->m_iteminfo.m_nMaxDur)
            return errItemFull;

        return _MoveItem(srcconslot, srcitemslot, dstconslot, dstitemslot);
    }

    // Check: source is stored-value slots 5, destination is main bag 1
    if (srcconslot == CONSLOT_DEPOSIT && IsGeneralBag(dstconslot))
    {
        if (dstitem && !_CorrectDepositSlot(dstitem, srcitemslot))
            return errItemTypeMismatch;

        if (dstitem && dstitem->m_iteminfo.m_nCurDur >= dstitem->m_iteminfo.m_nMaxDur)
            return errItemFull;

        return _MoveItem(srcconslot, srcitemslot, dstconslot, dstitemslot);
    }

    // Recovery stones and offhand equipment share one wargear slot.
    if((IsGeneralBag(srcconslot)&&dstconslot==CONSLOT_RECOVER)||
       (srcconslot==CONSLOT_RECOVER&&IsGeneralBag(dstconslot))){
        Item* incoming=dstconslot==CONSLOT_RECOVER?srcitem:dstitem;
        if(incoming){
            const auto* data=incoming->m_pTemplate;
            if(data->m_byType!=ITEMTYPE_RECOVER&&!(data->m_byType==ITEMTYPE_EQUIP&&data->m_bySubType==ITEMSUBTYPE_EQUIP_OFFHAND))return errItemTypeMismatch;
            if(!_Satisfied(m_pOwner,incoming)||!cqyh::wargear::ClassAllowed(data->m_nTemplateID,m_pOwner->GetClass()))return errItemUnsatisfied;
        }
        Item* old=srcconslot==CONSLOT_RECOVER?srcitem:dstitem;
        nResult=_MoveItem(srcconslot,srcitemslot,dstconslot,dstitemslot);
        if(nResult==errSuccess){
            if(old&&old->m_pTemplate->m_byType==ITEMTYPE_EQUIP&&old->m_iteminfo.m_nCurDur>0&&_Satisfied(m_pOwner,old)&&cqyh::wargear::ClassAllowed(old->m_pTemplate->m_nTemplateID,m_pOwner->GetClass()))old->OnUnEquip(m_pOwner,0,m_pOwner->GetClass(),NES_WARGEAR);
            if(incoming&&incoming->m_pTemplate->m_byType==ITEMTYPE_EQUIP&&incoming->m_iteminfo.m_nCurDur>0)incoming->OnEquip(m_pOwner,0,m_pOwner->GetClass(),NES_WARGEAR);
            if(incoming&&incoming->m_iteminfo.m_byBindType==BINDTYPE_BOE){incoming->m_iteminfo.m_byBindType=BINDTYPE_BINDED;CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,incoming);}
            CCliMessageHandler::GetInstance().DoSyncRoleEquipData(m_pOwner,m_pOwner,0);
        }
        return nResult;
    }

    // Check: source is storage 2, destination is main bag 1
    if (srcconslot == CONSLOT_BANK && IsGeneralBag(dstconslot))
    {
        if (_GetBagWeight() + srcitem->GetWeight() - (dstitem ? dstitem->GetWeight() : 0) > m_pOwner->GetAttr(catBagWeightLmt))
            return errItemBagTooHeavy;
    }

    // Check: source is main bag 1, destination is storage 2
    if (IsGeneralBag(srcconslot) && dstconslot == CONSLOT_BANK &&
        dstitem &&
        !(srcitem->m_pTemplate == dstitem->m_pTemplate && srcitem->m_iteminfo.m_byBindType == dstitem->m_iteminfo.m_byBindType))
    {
        if (_GetBagWeight() - srcitem->GetWeight() + dstitem->GetWeight() > m_pOwner->GetAttr(catBagWeightLmt))
            return errItemBagTooHeavy;
    }

    // Check: destination is neither storage 2 nor main bag 1
    if (dstconslot != CONSLOT_BANK && !IsGeneralBag(dstconslot))
        return errItemTypeMismatch;

    // Check: source is neither storage 2 nor main bag 1
    if (srcconslot != CONSLOT_BANK && !IsGeneralBag(srcconslot))
        return errItemTypeMismatch;

    nResult = _MoveItem(srcconslot, srcitemslot, dstconslot, dstitemslot);
    if (nResult == errSuccess && (srcconslot == CONSLOT_BANK) != (dstconslot == CONSLOT_BANK))
    {
        const INT64 now = CGameWorld::GetInstance().GetGameFrame();
        auto [burst, first] = WarehouseMoveBursts().try_emplace(this, WarehouseMoveBurst{now, false});
        if (!first)
        {
            burst->second.needsRefresh |= now - burst->second.lastFrame < WarehouseQuietFrames;
            burst->second.lastFrame = now;
        }
    }
    return nResult;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::SplitItem(UINT8 srcconslot, UINT8 srcitemslot, UINT8 dstconslot, UINT8 dstitemslot, INT16 itemcount)
{
#ifdef _ROBOT
    INT32 nRetCode = CRobotMessageHandler::GetInstance().DoSplitItem(m_pOwner, srcconslot, srcitemslot, dstconslot, dstitemslot, itemcount);
    LOG_CHECK_ERROR(nRetCode);
    return errSuccess;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    Item* srcitem = NULL;
    Item* dstitem = NULL;

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    if (m_pOwner->GetTrade()->IsTrading())
    {
        LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTradeItem(srcconslot, srcitemslot), errItemTrading);
        LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTradeItem(dstconslot, dstitemslot), errItemTrading);
    }
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(srcconslot, srcitemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(dstconslot, dstitemslot), errItemInvalidPos);

    srcitem = GetItem(srcconslot, srcitemslot);
    dstitem = GetItem(dstconslot, dstitemslot);

    LOG_PROCESS_ERROR_RET_CODE(srcitem, errItemNotFound);

    if (srcitem->m_pTemplate->m_byDurType != DURTYPE_STACK ||
        itemcount <= 0 || itemcount >= srcitem->m_iteminfo.m_nCurDur)
    {
        return errItemCannotSplit;
    }

    if ((srcconslot != dstconslot) && (srcconslot != CONSLOT_BANK) && (dstconslot != CONSLOT_BANK) && !(IsGeneralBag(srcconslot) && IsGeneralBag(dstconslot)))
    {
        return errItemTypeMismatch;
    }

    if (dstitem)
    {
        UINT32 real_count = 0;

        //Move onto an existing item
        if (srcitem->m_pTemplate != dstitem->m_pTemplate ||
            dstitem->m_iteminfo.m_nCurDur >= dstitem->m_pTemplate->m_nDur)
        {
            return errItemCannotSplit;
        }

        if (dstitem->m_iteminfo.m_nCurDur + itemcount <= dstitem->m_pTemplate->m_nDur)
        {
            real_count = itemcount;
        }
        else
        {
            real_count = dstitem->m_pTemplate->m_nDur - dstitem->m_iteminfo.m_nCurDur;
        }
        srcitem->m_iteminfo.m_nCurDur -= real_count;
        dstitem->m_iteminfo.m_nCurDur += real_count;

        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, srcitem);
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, dstitem);

        if (srcitem->m_pTemplate->m_byLog)
        {
            CCliMessageHandler::GetInstance().DoDLLogItem(
                m_pOwner->GetObjID(),
                m_pOwner->GetServerGroup(),
                srcitem->m_iteminfo.m_llGuid,
                srcitem->m_pTemplate->m_nTemplateID,
                real_count,
                ITEMLOG_SPLIT,
                ITEMACTION_DEC,
                dstitem->m_iteminfo.m_llGuid);

            CCliMessageHandler::GetInstance().DoDLLogItem(
                m_pOwner->GetObjID(),
                m_pOwner->GetServerGroup(),
                dstitem->m_iteminfo.m_llGuid,
                dstitem->m_pTemplate->m_nTemplateID,
                real_count,
                ITEMLOG_SPLIT,
                ITEMACTION_INC,
                srcitem->m_iteminfo.m_llGuid);
        }
    }
    else
    {
        //Move to an empty slot
        Item* newitem = CItemMgr::GetInstance().CopyItem(srcitem);
        LOG_PROCESS_ERROR(newitem);
        srcitem->m_iteminfo.m_nCurDur -= itemcount;
        newitem->m_iteminfo.m_nCurDur = itemcount;
        m_cons[dstconslot].insert(Container::value_type(dstitemslot, newitem));
        newitem->SetPos(dstconslot, dstitemslot);

        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, srcitem);
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, newitem);

        if (srcitem->m_pTemplate->m_byLog)
        {
            CCliMessageHandler::GetInstance().DoDLLogItem(
                m_pOwner->GetObjID(),
                m_pOwner->GetServerGroup(),
                srcitem->m_iteminfo.m_llGuid,
                srcitem->m_pTemplate->m_nTemplateID,
                itemcount,
                ITEMLOG_SPLIT,
                ITEMACTION_DEC,
                newitem->m_iteminfo.m_llGuid);

            CCliMessageHandler::GetInstance().DoDLLogItem(
                m_pOwner->GetObjID(),
                m_pOwner->GetServerGroup(),
                newitem->m_iteminfo.m_llGuid,
                newitem->m_pTemplate->m_nTemplateID,
                itemcount,
                ITEMLOG_SPLIT,
                ITEMACTION_ADD,
                srcitem->m_iteminfo.m_llGuid);
        }
    }

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

// Discard item
INT32 CItemBag::DeleteItem(UINT8 conslot, UINT8 itemslot, INT16 itemcount)
{
#ifdef _ROBOT
    INT32 nRetCode = CRobotMessageHandler::GetInstance().DoDeleteItem(m_pOwner, conslot, itemslot, itemcount);
    LOG_CHECK_ERROR(nRetCode);
    return errSuccess;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    BOOL bRet = FALSE;
    Item* item = NULL;
    CDrop* drop = NULL;
    DropContent content = { 0 };
    Item* splitItem = NULL;
    BOOL partial = FALSE;
    BOOL placed = FALSE;

    LOG_PROCESS_ERROR(m_pOwner->GetScene());
    LOG_PROCESS_ERROR(m_pOwner->GetGrid());
    PROCESS_ERROR_RET_CODE(!m_pOwner->GetGrid()->bRoleCannotDropItem, errItemCannotDestroy);

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    if (m_pOwner->GetTrade()->IsTrading())
    {
        LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTradeItem(conslot, itemslot), errItemTrading);
    }
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->IsFreeMode(), errFreeMode);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetLevel() >= g_GWConfig.nRoleLowLevel, errRoleLowLevel);

    item = GetItem(conslot, itemslot);
    LOG_PROCESS_ERROR_RET_CODE(item, errItemNotFound);
    PROCESS_ERROR_RET_CODE(item->m_pTemplate->m_byCanDelete, errItemCannotDestroy);
    PROCESS_ERROR_RET_CODE(cqyh_item_quantity::Valid(item->m_pTemplate->m_byDurType == DURTYPE_STACK,
        item->m_iteminfo.m_nCurDur, itemcount), errItemCannotSplit);
    if (item->m_pTemplate->m_byDurType == DURTYPE_STACK)
    {
        partial = itemcount < item->m_iteminfo.m_nCurDur;
    }

    // A partial drop owns a fresh GUID; the original bag object stays in its
    // slot until the scene has accepted the drop. Failure leaves it untouched.
    if (partial)
    {
        splitItem = CItemMgr::GetInstance().CopyItem(item);
        LOG_PROCESS_ERROR(splitItem);
        splitItem->m_iteminfo.m_nCurDur = itemcount;
    }

    drop = CGameWorld::GetInstance().NewDrop(0);
    LOG_PROCESS_ERROR(drop);

    content.m_type = DropContent::DROP_ITEM;
    content.m_item = partial ? splitItem : item;

    bRet = drop->Init(CGameWorld::GetInstance().GetDropID(drop), content, CDrop::DS_PLAYER);
    LOG_PROCESS_ERROR(bRet);

    if (item->m_iteminfo.m_byBindType == BINDTYPE_BINDED)
    {
        drop->AddOwner(m_pOwner->GetObjID());
    }

    bRet = m_pOwner->GetScene()->AddDrop(drop, m_pOwner->GetX(), m_pOwner->GetY(), m_pOwner->GetZ(), m_pOwner->GetObjID());
    if (bRet)
    {
        placed = TRUE;
        nResult = partial
            ? DeleteItemPos(conslot, itemslot, itemcount, ITEMLOG_USER_REQUEST, splitItem->m_iteminfo.m_llGuid)
            : RemoveItem(conslot, itemslot, ITEMLOG_USER_REQUEST);
        LOG_PROCESS_ERROR(nResult == errSuccess);
        splitItem = NULL; // ownership transferred to the scene
        drop = NULL;
    }
    else
    {
        nResult = errItemDropTooMany;
        goto Exit0;
    }

    return errSuccess;

Exit0:
    if (drop)
    {
        if (placed) m_pOwner->GetScene()->RemoveDrop(drop);
        // Full drops still belong to the bag on failure; partial copies are
        // disposed below. Do not let UnInit destroy either pointer twice.
        drop->m_content.m_type = DropContent::DROP_INVALID;
        drop->UnInit();
        CGameWorld::GetInstance().DelDrop(drop);
    }
    if (splitItem) CItemMgr::GetInstance().DestroyItem(splitItem);
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::SellItem(UINT8 conslot, UINT8 itemslot, INT32 shoptypesell, INT16 itemcount)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else // _ROBOT

    INT32 nRetCode = 0;
    INT32 nResult = errItemUnknown;
    Item* item = NULL;
    Item* soldItem = NULL;
    INT32 sellprice = 0;
    INT64 stackPrice = 0;
    INT64 actualCredit = 0;
    BOOL partial = FALSE;

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);

    item = GetItem(conslot, itemslot);
    LOG_PROCESS_ERROR_RET_CODE(item, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(item->m_pTemplate->m_byCanSell, errItemCannotSell);
    LOG_PROCESS_ERROR_RET_CODE(item->m_iteminfo.m_dwRoleID == 0, errItemAlreadySigned);

    // Ignore shop type; items can be sold to any shop
    LOG_PROCESS_ERROR_RET_CODE(item->m_pTemplate->m_nShopTypeSell == 0 || shoptypesell == 0 || item->m_pTemplate->m_nShopTypeSell == shoptypesell, errShopTypeSell);
    PROCESS_ERROR_RET_CODE(cqyh_item_quantity::Valid(item->m_pTemplate->m_byDurType == DURTYPE_STACK,
        item->m_iteminfo.m_nCurDur, itemcount), errItemCannotSplit);
    if (item->m_pTemplate->m_byDurType == DURTYPE_STACK)
    {
        partial = itemcount < item->m_iteminfo.m_nCurDur;
        stackPrice = cqyh_item_quantity::StackSalePrice(item->m_pTemplate->m_nSellPrice, itemcount);
        PROCESS_ERROR_RET_CODE(stackPrice > 0 && stackPrice <= 0x7fffffff, errItemCannotSell);
        sellprice = (INT32)stackPrice;
    }
    else
    {
        sellprice = _GetSellPrice(item);
    }
    LOG_PROCESS_ERROR(sellprice > 0);
    // Retain native FCM reductions; reject a sale that would lose proceeds to
    // a wallet cap before removing its item. AddMoney remains authoritative.
    actualCredit = m_pOwner->GetFcmState() == fcmsNone ? 0 :
        (m_pOwner->GetFcmState() == fcmsHalf ? sellprice / 2 : sellprice);
    PROCESS_ERROR_RET_CODE(actualCredit <= m_moneys_limit[MONEYTYPE_02] - m_moneys[MONEYTYPE_02], errItemTotalMoneyExceeded);
    PROCESS_ERROR_RET_CODE(m_moneys_daily_earned_limit[MONEYTYPE_02] <= 0 ||
        actualCredit <= m_moneys_daily_earned_limit[MONEYTYPE_02] - m_moneys_daily_earned[MONEYTYPE_02], errItemDailyMoneyExceeded);
    PROCESS_ERROR_RET_CODE(m_moneys_weekly_earned_limit[MONEYTYPE_02] <= 0 ||
        actualCredit <= m_moneys_weekly_earned_limit[MONEYTYPE_02] - m_moneys_weekly_earned[MONEYTYPE_02], errItemWeekMoneyExceeded);
    if (partial)
    {
        soldItem = CItemMgr::GetInstance().CopyItem(item);
        LOG_PROCESS_ERROR(soldItem);
        soldItem->m_iteminfo.m_nCurDur = itemcount;
    }
    else
        soldItem = item;
    nResult = partial
        ? DeleteItemPos(conslot, itemslot, itemcount, ITEMLOG_SELL, soldItem->m_iteminfo.m_llGuid)
        : RemoveItem(conslot, itemslot, ITEMLOG_SELL);
    LOG_PROCESS_ERROR(nResult == errSuccess);

    _AddItemToSoldList(soldItem);
    soldItem = NULL;

    AddMoney(MONEYTYPE_02, sellprice, MONEYLOG_SELL_ITEM, 0);

    CStatistic::GetInstance().OnAddMoney(m_pOwner, avdSaleMoneyTotal, MONEYTYPE_02, sellprice);

    return errSuccess;

Exit0:
    if (partial && soldItem) CItemMgr::GetInstance().DestroyItem(soldItem);
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::ViewSoldItems()
{
#ifdef _ROBOT
    return errItemUnknown;
#else

    CCliMessageHandler::GetInstance().DoSendSoldItemList(m_pOwner, m_soldlist);
    return errSuccess;
#endif // _ROBOT
}

INT32 CItemBag::BuyBackItem(UINT8 slot)
{
    Item* item = NULL;
    std::list<Item*>::iterator it = m_soldlist.begin();
    INT32 sellprice = 0;
    INT32 nResult = errItemUnknown;

    LOG_PROCESS_ERROR(slot < MAX_SOLD_ITEMS);
    PROCESS_ERROR(slot < m_soldlist.size());

    std::advance(it, slot);
    item = (*it);
    LOG_PROCESS_ERROR(item);

    sellprice = _GetSellPrice(item);
    LOG_PROCESS_ERROR(sellprice > 0);

    PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= sellprice, errItemNotEnoughMoneytype02);

    nResult = AddItem(item, ITEMLOG_BUY_BACK, 0);
    PROCESS_ERROR(nResult == errSuccess);

    SubMoney(MONEYTYPE_02, sellprice, MONEYLOG_BUY_BACK, 0);
    m_soldlist.erase(it);

    return errSuccess;

Exit0:
    return nResult;
}

// WS93/94 portable repair: preflight all charges before changing any gear.
INT32 CItemBag::UseDurabilityOil(UINT8 conslot, UINT8 itemslot, bool& failed)
{
    failed=true;
#ifdef _ROBOT
    return errItemCannotRepair;
#else
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(conslot!=CONSLOT_DEFAULT&&conslot!=CONSLOT_EQUIPPED)return errItemInvalidPos;
    Item* item=GetItem(conslot,itemslot);if(!item)return errItemNotFound;
    if(item->m_pTemplate->m_byType!=ITEMTYPE_EQUIP)return errItemCannotRepair;
    const auto* equip=static_cast<const EQUIP_DATA*>(item->m_pTemplate);
    if(!equip->m_nCanRepair||equip->m_nDur<=0||item->m_iteminfo.m_nMaxDur<=0)return errItemCannotRepair;
    const INT64 cap=INT64(equip->m_nDur)*2;
    if(item->m_iteminfo.m_nMaxDur>=cap||cap>2147483647)return errItemCannotRepair;
    if(GetItemCount(110012)<1)return errItemNotEnough;
    const INT32 result=DeleteItemId(110012,1,ITEMLOG_USE_ITEM,FALSE,0);
    if(result!=errSuccess)return result;
    const INT32 chance=static_cast<INT32>(RATE_MAX-INT64(item->m_iteminfo.m_nMaxDur)*RATE_MAX/cap);
    if(g_Random(RATE_MAX)<chance){
        const INT64 increased=INT64(item->m_iteminfo.m_nMaxDur)+1000;
        item->m_iteminfo.m_nMaxDur=static_cast<INT32>(increased<cap?increased:cap);
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,item);
        failed=false;
    }
    return errSuccess;
#endif
}

INT32 CItemBag::PortableRepair(UINT8 conslot, UINT8 itemslot, INT32 oil, bool all)
{
#ifdef _ROBOT
    return errItemCannotRepair;
#else
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(oil!=0&&oil!=80010&&oil!=80011)return errItemCannotUse;
    if(all&&oil)return errItemCannotUse;
    std::vector<Item*> selected;
    if(all){
        for(ConIt it=m_cons[CONSLOT_EQUIPPED].begin();it!=m_cons[CONSLOT_EQUIPPED].end();++it){
            Item* item=it->second;
            if(item->m_pTemplate->m_byType==ITEMTYPE_EQUIP&&
               static_cast<const EQUIP_DATA*>(item->m_pTemplate)->m_nCanRepair&&
               item->m_iteminfo.m_nCurDur<item->m_iteminfo.m_nMaxDur)selected.push_back(item);
        }
    }else{
        if(conslot!=CONSLOT_DEFAULT&&conslot!=CONSLOT_EQUIPPED)return errItemInvalidPos;
        Item* item=GetItem(conslot,itemslot);if(!item)return errItemNotFound;
        if(item->m_pTemplate->m_byType!=ITEMTYPE_EQUIP)return errItemCannotRepair;
        if(!static_cast<const EQUIP_DATA*>(item->m_pTemplate)->m_nCanRepair)return errItemCannotRepair;
        if(item->m_iteminfo.m_nCurDur>=item->m_iteminfo.m_nMaxDur)return errItemNoNeedRepair;
        selected.push_back(item);
    }
    if(selected.empty())return errItemNoNeedRepair;
    INT64 total=0;INT32 oils=0;
    for(Item* item:selected){
        const auto* equip=static_cast<const EQUIP_DATA*>(item->m_pTemplate);
        const int missing=item->m_iteminfo.m_nMaxDur-item->m_iteminfo.m_nCurDur;
        if(item->m_iteminfo.m_nCurDur<0||missing<=0)return errItemCannotRepair;
        if(oil){
            if(oil==80010&&!cqyh::repair::BasicOilAllowed(item->m_iteminfo.m_nTemplateID))return errItemCannotRepair;
            oils=cqyh::repair::OilCount(missing,equip->m_bySubType==ITEMSUBTYPE_EQUIP_WEAPON||equip->m_bySubType==ITEMSUBTYPE_EQUIP_CHEST_ARMOR);
        }else{
            const auto cost=cqyh::repair::Cost(missing,equip->m_nRepairCost,equip->m_nDur);
            if(cost<0)return errItemCannotRepair;total+=cost;
            if(total>2147483647)return errItemNotEnoughMoneytype02;
        }
    }
    if(oil){
        if(GetItemCount(oil)<oils)return errItemNotEnough;
        const int result=DeleteItemId(oil,oils,ITEMLOG_USE_ITEM,FALSE,0);
        if(result!=errSuccess)return result;
    }else{
        if(GetMoney(MONEYTYPE_02)<total)return errItemNotEnoughMoneytype02;
        const int result=SubMoney(MONEYTYPE_02,static_cast<INT32>(total),MONEYLOG_REPAIR,0);
        if(result!=errSuccess)return result;
    }
    for(Item* item:selected){
        const bool broken=item->m_iteminfo.m_nCurDur==0;
        item->m_iteminfo.m_nCurDur=item->m_iteminfo.m_nMaxDur;
        if(broken&&item->m_iteminfo.m_byConSlot==CONSLOT_EQUIPPED)
            item->OnEquip(m_pOwner,EquipmentRefineLevel(item->m_iteminfo.m_byItemSlot),m_pOwner->GetClass(),item->m_iteminfo.m_byItemSlot);
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,item);
        m_pOwner->GetAchievementList().AddVariable(avdItemRepairCount,1);
    }
    CCliMessageHandler::GetInstance().DoSendRepairItem(m_pOwner);
    return errSuccess;
#endif
}

INT32 CItemBag::RepairItem(UINT8 conslot, UINT8 itemslot, BOOL bSpecial)
{
#ifdef _ROBOT
    // TODO:
    return errItemUnknown;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    Item* item = GetItem(conslot, itemslot);

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(item, errItemNotFound);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);

    if (item->m_iteminfo.m_nCurDur < item->m_iteminfo.m_nMaxDur)
    {
        const EQUIP_DATA* equip_data = (const EQUIP_DATA*)item->m_pTemplate;
        INT32 repair_cost = 0;
        UINT16 old_cur = item->m_iteminfo.m_nCurDur;

        LOG_PROCESS_ERROR_RET_CODE(equip_data->m_nCanRepair, errItemCannotRepair);
        LOG_PROCESS_ERROR(equip_data->m_nRepairCost > 0);
        LOG_PROCESS_ERROR(equip_data->m_nDur > 0);

        if (bSpecial)
        {
            repair_cost = (INT64)(item->m_iteminfo.m_nMaxDur - item->m_iteminfo.m_nCurDur) * equip_data->m_nSpecialRepairCost / equip_data->m_nDur;
        }
        else
        {
            repair_cost = (INT64)(item->m_iteminfo.m_nMaxDur - item->m_iteminfo.m_nCurDur) * equip_data->m_nRepairCost / equip_data->m_nDur;
        }

        if (repair_cost > 0)
        {
            PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= repair_cost, errItemNotEnoughMoneytype02);

            SubMoney(MONEYTYPE_02, repair_cost, MONEYLOG_REPAIR, 0);

            CStatistic::GetInstance().OnAddMoney(m_pOwner, avdRepairMoneyTotal, MONEYTYPE_02, repair_cost);
            CStatistic::GetInstance().OnCompareMaxValue(m_pOwner, avdRepairMoneyMax, repair_cost);
        }

        if (!bSpecial)
            item->m_iteminfo.m_nMaxDur -= (item->m_iteminfo.m_nMaxDur - item->m_iteminfo.m_nCurDur) / 30;

        item->m_iteminfo.m_nCurDur = item->m_iteminfo.m_nMaxDur;
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);

        m_pOwner->GetAchievementList().AddVariable(avdItemRepairCount, 1);

        if (conslot == CONSLOT_EQUIPPED && old_cur == 0 && item->m_iteminfo.m_nCurDur > 0)
        {
            item->OnEquip(m_pOwner, EquipmentRefineLevel(itemslot), m_pOwner->GetClass(), itemslot);
        }
    }
    else
        return errItemNoNeedRepair;

    CCliMessageHandler::GetInstance().DoSendRepairItem(m_pOwner);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::RepairAllEquippedItem()
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    INT32 total_repair_cost = 0;
    std::list<Item*> to_be_repaired;

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);

    for (ConIt it = m_cons[CONSLOT_EQUIPPED].begin(); it != m_cons[CONSLOT_EQUIPPED].end(); ++it)
    {
        Item* item = it->second;
        if (item->m_iteminfo.m_nCurDur < item->m_iteminfo.m_nMaxDur)
        {
            const EQUIP_DATA* equip_data = (const EQUIP_DATA*)item->m_pTemplate;
            if (equip_data->m_nCanRepair)
            {
                INT32 repair_cost = 0;

                LOG_PROCESS_ERROR(equip_data->m_nRepairCost > 0);
                LOG_PROCESS_ERROR(equip_data->m_nDur > 0);

                repair_cost = (item->m_iteminfo.m_nMaxDur - item->m_iteminfo.m_nCurDur) * equip_data->m_nRepairCost / equip_data->m_nDur;
                total_repair_cost += repair_cost;

                to_be_repaired.push_back(item);
            }
        }
    }

    if (to_be_repaired.empty())
        return errItemNoNeedRepair;

    if (total_repair_cost > 0)
    {
        if (GetMoney(MONEYTYPE_02) < total_repair_cost)
            return errItemNotEnoughMoneytype02;

        SubMoney(MONEYTYPE_02, total_repair_cost, MONEYLOG_REPAIR, 0);

        CStatistic::GetInstance().OnAddMoney(m_pOwner, avdRepairMoneyTotal, MONEYTYPE_02, total_repair_cost);
        CStatistic::GetInstance().OnCompareMaxValue(m_pOwner, avdRepairMoneyMax, total_repair_cost);
    }

    for (std::list<Item*>::iterator it = to_be_repaired.begin(); it != to_be_repaired.end(); ++it)
    {
        Item* item = *it;
        if (item->m_iteminfo.m_nCurDur < item->m_iteminfo.m_nMaxDur)
        {
            UINT16 old_cur = item->m_iteminfo.m_nCurDur;

            item->m_iteminfo.m_nMaxDur -= (item->m_iteminfo.m_nMaxDur - item->m_iteminfo.m_nCurDur) / 30;
            item->m_iteminfo.m_nCurDur = item->m_iteminfo.m_nMaxDur;
            CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);

            m_pOwner->GetAchievementList().AddVariable(avdItemRepairCount, 1);

            if (old_cur == 0 && item->m_iteminfo.m_nCurDur > 0)
            {
                item->OnEquip(m_pOwner, EquipmentRefineLevel(item->m_iteminfo.m_byItemSlot), m_pOwner->GetClass(), item->m_iteminfo.m_byItemSlot);
            }
        }
    }

    CCliMessageHandler::GetInstance().DoSendRepairItem(m_pOwner);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

// Identify item?
INT32 CItemBag::IdentifyItem(UINT8 conslot, UINT8 itemslot)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    Item* item = GetItem(conslot, itemslot);
    const EQUIP_DATA* equip_data = NULL;
    INT32 require_money = 0;

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(item, errItemNotFound);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);
    LOG_PROCESS_ERROR_RET_CODE(conslot != CONSLOT_EQUIPPED && conslot != CONSLOT_HERO_EQUIPPED, errItemEquipped);
    LOG_PROCESS_ERROR_RET_CODE(item->m_iteminfo.m_byIdentified == 0, errItemAlreadyIdentified);

    equip_data = (const EQUIP_DATA*)item->m_pTemplate;
    require_money = equip_data->m_nIdentifyCost;

    if (require_money > 0)
    {
        PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= require_money, errItemNotEnoughMoneytype02);
        SubMoney(MONEYTYPE_02, require_money, MONEYLOG_IDENTIFY_ITEM, 0);
    }

    CCliMessageHandler::GetInstance().DoSendIdentifyResult(m_pOwner, errSuccess);
    item->m_iteminfo.m_byIdentified = 1;
    CItemMgr::GetInstance().GenerateRandomAttributes(item);
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);

    if (item->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_IDENTIFY,
            item->m_iteminfo);
    }

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::RandomizeItem(UINT8 conslot, UINT8 itemslot)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    Item* item = GetItem(conslot, itemslot);
    const EQUIP_DATA* equip_data = NULL;
    INT32 require_money = 0;

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(item, errItemNotFound);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);
    LOG_PROCESS_ERROR_RET_CODE(conslot != CONSLOT_EQUIPPED && conslot != CONSLOT_HERO_EQUIPPED, errItemEquipped);
    LOG_PROCESS_ERROR_RET_CODE(item->m_iteminfo.m_byIdentified == 1, errItemNotIdentified);

    equip_data = (const EQUIP_DATA*)item->m_pTemplate;
    require_money = equip_data->m_nIdentifyCost;

    if (require_money > 0)
    {
        PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= require_money, errItemNotEnoughMoneytype02);
        SubMoney(MONEYTYPE_02, require_money, MONEYLOG_RANDOMIZE_ITEM, 0);
    }

    if (m_randomize_item == NULL)
    {
        m_randomize_item = CItemMgr::GetInstance().CopyItem(item);
        LOG_PROCESS_ERROR(m_randomize_item);
    }
    else
    {
        m_randomize_item->m_iteminfo = item->m_iteminfo;
        m_randomize_item->m_pTemplate = item->m_pTemplate;
    }

    CItemMgr::GetInstance().GenerateRandomAttributes(m_randomize_item);
    CCliMessageHandler::GetInstance().DoSendRandomizeItem(m_pOwner, m_randomize_item);

    CAdventure::GetInstance().OnRandomizeEquip(m_pOwner);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::ConfirmRandomizeItem()
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    Item* item = NULL;
    INT32 require_money = 100;//Temporary: 100

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR(m_randomize_item);

    item = GetItem(m_randomize_item->m_iteminfo.m_byConSlot, m_randomize_item->m_iteminfo.m_byItemSlot);
    LOG_PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(item->m_iteminfo.m_llGuid == m_randomize_item->m_iteminfo.m_llGuid);
    LOG_PROCESS_ERROR(item->m_pTemplate == m_randomize_item->m_pTemplate);

    memcpy(item->m_iteminfo.m_wRandomAttrID, m_randomize_item->m_iteminfo.m_wRandomAttrID, sizeof(item->m_iteminfo.m_wRandomAttrID));
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);

    if (item->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_RANDOMIZE,
            item->m_iteminfo);
    }

    _ClearRandomizeItem();

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::Refine(UINT8 refineslot, UINT8 addequip, UINT8 conslot, UINT8 itemslot)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    const REFINE_DATA* refine_data = NULL;
    Item* src_item = NULL;
    INT32 src_item_pow = 0;
    UINT32 refine_success_rate = 0;

    LOG_PROCESS_ERROR(m_pOwner);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR(refineslot < NES_TOTAL);
    LOG_PROCESS_ERROR_RET_CODE(m_refine_levels[refineslot] < MAX_REFINE_LEVEL, errItemMaxRefineLevel);

    if (addequip)
    {
        src_item = GetItem(conslot, itemslot);
        LOG_PROCESS_ERROR_RET_CODE(src_item, errItemNotFound);
        LOG_PROCESS_ERROR(src_item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);
        LOG_PROCESS_ERROR(_CorrectSlot(src_item, refineslot));
        src_item_pow = _GetPow(src_item);
    }

    refine_data = CDataManager<REFINE_DATA>::GetInstance().GetData(m_refine_levels[refineslot] + 1);
    LOG_PROCESS_ERROR(refine_data);
    LOG_PROCESS_ERROR(refine_data->m_nCost > 0);
    LOG_PROCESS_ERROR(refine_data->m_nBasePow > 0);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetSpirit().GetLevel() >= refine_data->m_nRequireLevel, errItemMaxRefineLevel);

    if (GetMoney(MONEYTYPE_01) < refine_data->m_nCost)
        return errItemNotEnoughMoneytype01;

    //Remove item and deduct money
    if (addequip)
    {
        DeleteItemPos(conslot, itemslot, 1, ITEMLOG_REFINE_ITEM, 0);
        src_item = NULL;
    }

    SubMoney(MONEYTYPE_01, refine_data->m_nCost, MONEYLOG_REFINE_ITEM, 0);

    //Calculate enhancement success rate
    refine_success_rate = refine_data->m_dwSuccessRate;
    if (addequip)
    {
        refine_success_rate += src_item_pow * 100 / refine_data->m_nBasePow;
    }
    if (g_Random(10000) >= refine_success_rate)
    {
        //Failed...
        CCliMessageHandler::GetInstance().DoSendRefineResult(m_pOwner, refineslot, 0, m_refine_levels[refineslot]);
        return errSuccess;
    }

    SetRefineLevel(refineslot, m_refine_levels[refineslot] + 1);

    //Server-wide announcement
    if (refine_data->m_nBroadCast)
    {
        char szBroadcast[1024];
        const char* pcszFormat = CGameWorld::GetInstance().GetString(essItemRefineSuccess);
        LOG_CHECK_ERROR(pcszFormat);

        if (pcszFormat)
        {
            snprintf(szBroadcast, 1024, "<#P0:<#PN:%s>><#E:%d><#EL:%d><#T:%s>", m_pOwner->GetName(), refineslot, m_refine_levels[refineslot], pcszFormat);
        }
        else
        {
            strxcpy(szBroadcast, "cannot found essItemRefineSuccess", sizeof(szBroadcast));
        }
        m_pOwner->Say(cctGroup, cltTvShow, szBroadcast);
    }

    CAdventure::GetInstance().OnRefineEquip(m_pOwner);

    m_pOwner->GetAchievementList().AddVariable(avdTotalRefineTime, 1);	// Total equipment enhancement attempts

    return errSuccess;

Exit0:
    m_pOwner->GetAchievementList().AddVariable(avdRefineFailTime, 1);	// Failed enhancement attempts

    return nResult;

#endif // _ROBOT
}

void CItemBag::SetRefineLevel(UINT8 refineslot, UINT16 level)
{
    if (refineslot >= NES_TOTAL) return; // Extra equipment slots have no refinement storage.
    Item* equipped_item = GetItem(CONSLOT_EQUIPPED, refineslot);
    UINT16 old_min_level = MAX_REFINE_LEVEL;
    UINT16 cur_min_level = MAX_REFINE_LEVEL;

    if (m_refine_levels[refineslot] == level)
        return;

    //Recalculate attributes if an item is equipped in the enhanced slot
    if (equipped_item && equipped_item->m_pTemplate->m_byType == ITEMTYPE_EQUIP && equipped_item->m_iteminfo.m_nCurDur > 0 && m_refine_levels[refineslot] > 0)
    {
        const REFINE_ATTR_DATA* refine_attr_data = CDataManager<REFINE_ATTR_DATA>::GetInstance().GetData(REFINE_ATTR_DATA::MakeKey(m_refine_levels[refineslot], m_pOwner->GetClass(), refineslot));
        if (refine_attr_data)
        {
            for (INT32 i = 0; i < refine_attr_data->m_nNodeCount; i++)
                CModifierTree::GetInstance().RollBackExtraNode(refine_attr_data->m_pAttrData[i]->m_nNodeID, m_pOwner, NULL);
        }
    }

    for (INT32 i = 0; i < NES_TOTAL; i++)
    {
        if (m_refine_levels[i] < old_min_level)
            old_min_level = m_refine_levels[i];
    }

    m_refine_levels[refineslot] = level;

    if (equipped_item && equipped_item->m_pTemplate->m_byType == ITEMTYPE_EQUIP && equipped_item->m_iteminfo.m_nCurDur > 0 && m_refine_levels[refineslot] > 0)
    {
        const REFINE_ATTR_DATA* refine_attr_data = CDataManager<REFINE_ATTR_DATA>::GetInstance().GetData(REFINE_ATTR_DATA::MakeKey(m_refine_levels[refineslot], m_pOwner->GetClass(), refineslot));
        if (refine_attr_data)
        {
            for (INT32 i = 0; i < refine_attr_data->m_nNodeCount; i++)
                CModifierTree::GetInstance().ApplyExtraNode(refine_attr_data->m_pAttrData[i]->m_nNodeID, m_pOwner, NULL);
        }
    }

    for (INT32 i = 0; i < NES_TOTAL; i++)
    {
        if (m_refine_levels[i] < cur_min_level)
            cur_min_level = m_refine_levels[i];
    }

    //Calculate enhancement-activated attributes
    if (old_min_level != cur_min_level)
    {
        const REFINE_ATTR_DATA* old_data = CDataManager<REFINE_ATTR_DATA>::GetInstance().GetData(REFINE_ATTR_DATA::MakeKey(old_min_level, m_pOwner->GetClass(), NES_TOTAL));
        const REFINE_ATTR_DATA* cur_data = CDataManager<REFINE_ATTR_DATA>::GetInstance().GetData(REFINE_ATTR_DATA::MakeKey(cur_min_level, m_pOwner->GetClass(), NES_TOTAL));

        if (old_data)
        {
            for (INT32 i = 0; i < old_data->m_nNodeCount; i++)
                CModifierTree::GetInstance().RollBackExtraNode(old_data->m_pAttrData[i]->m_nNodeID, m_pOwner, NULL);
        }

        if (cur_data)
        {
            for (INT32 i = 0; i < cur_data->m_nNodeCount; i++)
                CModifierTree::GetInstance().RollBackExtraNode(cur_data->m_pAttrData[i]->m_nNodeID, m_pOwner, NULL);
        }
    }

#ifndef _ROBOT
    CCliMessageHandler::GetInstance().DoSendRefineResult(m_pOwner, refineslot, 1, m_refine_levels[refineslot]);
#endif // _ROBOT
}

INT32 CItemBag::SignItem(UINT8 conslot, UINT8 itemslot)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else // _ROBOT

    INT32 nResult = errItemUnknown;
    Item* item = GetItem(conslot, itemslot);

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(item, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(item->m_pTemplate->m_byType == ITEMTYPE_EQUIP, errItemCannotSign);
    LOG_PROCESS_ERROR_RET_CODE(conslot != CONSLOT_EQUIPPED && conslot != CONSLOT_HERO_EQUIPPED, errItemEquipped);
    LOG_PROCESS_ERROR_RET_CODE(item->m_iteminfo.m_dwRoleID == 0, errItemAlreadySigned);
    LOG_PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= SIGN_ITEM_COST, errItemNotEnoughMoneytype02);

    SubMoney(MONEYTYPE_02, SIGN_ITEM_COST, MONEYLOG_SIGN_ITEM_COST, 0);

    item->m_iteminfo.m_dwRoleID = m_pOwner->GetObjID();
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);

    if (item->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_SIGN,
            item->m_iteminfo);
    }

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::AuctionSell(UINT8 conslot, UINT8 itemslot, UINT8 byAuctionTimeType, UINT8 byOpen, INT64 llprice, INT64 llbuyoutPrice, INT64 llDepositePrice)
{
#ifdef _ROBOT
    return errItemUnknown;
#else

    INT32 nCurDur = 0;
    INT32 nRetCode = 0;
    INT32 nResult = errItemUnknown;
    UINT32 dwItemInfoSize = 0;
    char szItemInfo[256] = { 0 };
    Item* item = GetItem(conslot, itemslot);
    const bool gmm = WsGmmContract::IsChannel(byOpen);
    INT32 listingFee = 0;

    // Default code: check VIP level
    //if (m_pOwner->GetVIPLevel() < vlLevel3)
    //{
    //	CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    //	PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);
    //
    //	nResult = m_pOwner->CanInteract(npc);
    //	PROCESS_ERROR(nResult == errSuccess);
    //
    //	LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractAuction, errNpcNoSuchFunction);
    //}

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(item, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(item->m_pTemplate->m_bAuction, errItemCannotAuction);
    LOG_PROCESS_ERROR_RET_CODE(item->m_iteminfo.m_byBindType != BINDTYPE_BINDED, errItemBinded);
    LOG_PROCESS_ERROR_RET_CODE(gmm ? (llprice > 0 && llprice <= ONE_TIME_MAX_MONEY && llbuyoutPrice == llprice && llDepositePrice == llprice) : llprice >= item->m_pTemplate->m_nDefaultAuctionPrice, errAuctionSellingPriceLow);
    LOG_PROCESS_ERROR_RET_CODE(byAuctionTimeType < MAX_AUCTION_TIME_INTERVAL_TYPE, errAuctionUnknown);    // Invalid time type
    if (gmm) {
        LOG_PROCESS_ERROR_RET_CODE(conslot == CONSLOT_DEFAULT || conslot == CONSLOT_BANK || conslot == CONSLOT_RESOURCE, errItemInvalidPos);
        LOG_PROCESS_ERROR_RET_CODE(item->m_iteminfo.m_dwRoleID == 0, errItemAlreadySigned);
        dwItemInfoSize = item->m_iteminfo.Save(szItemInfo);
        LOG_PROCESS_ERROR_RET_CODE(dwItemInfoSize <= BUFFER_ATTACH_LEN, errItemCannotAuction);
    }
    if(item->m_iteminfo.m_wFifthRandomAttrID){
        dwItemInfoSize=item->m_iteminfo.Save(szItemInfo);
        LOG_PROCESS_ERROR_RET_CODE(dwItemInfoSize<=BUFFER_ATTACH_LEN,errItemCannotAuction);
    }
    LOG_PROCESS_ERROR(item->m_pTemplate->m_nAuctionFee);
    listingFee = gmm ? WsGmmContract::ListingGoldFee * (byAuctionTimeType + 1) : item->m_pTemplate->m_nAuctionFee[byAuctionTimeType];
    LOG_PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= listingFee, errItemNotEnoughMoneytype02);

    // Deduct the fee
    nRetCode = SubMoney(MONEYTYPE_02, listingFee, MONEYLOG_AUCTION_SELL_COST, 0);
    LOG_PROCESS_ERROR(nRetCode == errSuccess);

    // Save item->m_iteminfo before deleting the item; DeleteItemPos destroys the pointed-to object
    dwItemInfoSize = item->m_iteminfo.Save(szItemInfo);

    // Delete item
    nRetCode = DeleteItemPos(conslot, itemslot,
        item->m_pTemplate->m_byDurType == DURTYPE_STACK ? item->m_iteminfo.m_nCurDur : 1,
        ITEMLOG_AUCTION_SELL, 0);
    LOG_PROCESS_ERROR(nRetCode == errSuccess);

    // Add player variable
    m_pOwner->GetAchievementList().AddVariable(avdAuctionSellCount, 1);

    // Send packet to MS
    CCliMessageHandler::GetInstance().DoMSAuctionSell(errSuccess, m_pOwner->GetObjID(), byAuctionTimeType, byOpen, llprice, llbuyoutPrice, llDepositePrice, szItemInfo, dwItemInfoSize);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::AuctionBuy(UINT32 auctionid, INT64 llBidPrice, INT64 llAuctionPrice, INT64 llDepositPrice, UINT8 byBuyType)
{
#ifdef _ROBOT
    return errItemUnknown;
#else

    INT32 nRetCode = 0;
    INT32 nResult = errItemUnknown;
    const bool gmm = (byBuyType & WsGmmContract::ChannelFlag) != 0;
    const INT32 currency = gmm ? MONEYTYPE_04 : MONEYTYPE_02;
    LOG_PROCESS_ERROR((byBuyType & ~(WsGmmContract::ChannelFlag | WsGmmContract::BuyTypeMask)) == 0);
    byBuyType &= WsGmmContract::BuyTypeMask;

    // Default code: check VIP level
    //if (m_pOwner->GetVIPLevel() < vlLevel3)
    //{
    //	CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    //	PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);
    //
    //	nResult = m_pOwner->CanInteract(npc);
    //	PROCESS_ERROR(nResult == errSuccess);
    //
    //	LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractAuction, errNpcNoSuchFunction);
    //}

    LOG_PROCESS_ERROR(byBuyType == EAuctionBuyType::eabtBuyout || (!gmm && byBuyType == EAuctionBuyType::eabtBid));
    LOG_PROCESS_ERROR_RET_CODE(llDepositPrice >= 0 && llDepositPrice <= ONE_TIME_MAX_MONEY && (!gmm || llDepositPrice > 0), errAuctionUnknown);
    LOG_PROCESS_ERROR_RET_CODE(!gmm || llDepositPrice == llAuctionPrice, errAuctionUnknown);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);

    // For both buyout and bidding, deduct only the deposit
    LOG_PROCESS_ERROR_RET_CODE(GetMoney(currency) >= llDepositPrice, errItemNotEnoughMoneytype02);

    // Deduct the deposit
    nRetCode = llDepositPrice ? SubMoney(currency, llDepositPrice, MONEYLOG_AUCTION_DEPOSIT_COST, 0) : errSuccess;
    LOG_PROCESS_ERROR_RET_CODE(nRetCode == errSuccess, nRetCode);
    if (gmm) { UINT32 balance = UINT32(GetMoneyInfo(MONEYTYPE_04)); CCliMessageHandler::GetInstance().DoCommerceNotify(m_pOwner, 657, &balance, sizeof(balance)); }

    // The price field sent depends on bid type and directly affects the Auction object and client display
    if (byBuyType == EAuctionBuyType::eabtBuyout)
    {
        CCliMessageHandler::GetInstance().DoMSAuctionBuy(errSuccess, m_pOwner->GetObjID(), auctionid, llAuctionPrice);
    }
    else if (byBuyType == EAuctionBuyType::eabtBid)
    {
        CCliMessageHandler::GetInstance().DoMSAuctionBuy(errSuccess, m_pOwner->GetObjID(), auctionid, llBidPrice);
    }

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::AuctionPay(UINT32 auctionid, INT64 llprice)
{
#ifdef _ROBOT
    return errItemUnknown;
#else

    INT32 nRetCode = 0;
    INT32 nResult = errItemUnknown;

    // Default code: check VIP level
    //if (m_pOwner->GetVIPLevel() < vlLevel3)
    //{
    //	CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    //	PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);
    //
    //	nResult = m_pOwner->CanInteract(npc);
    //	PROCESS_ERROR(nResult == errSuccess);
    //
    //	LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractAuction, errNpcNoSuchFunction);
    //}

    //LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    //LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= llprice, errItemNotEnoughMoneytype02);

    // Deduct buyout or bid amount
    SubMoney(MONEYTYPE_02, llprice, MONEYLOG_AUCTION_LEFT_MONEY, 0);

    CCliMessageHandler::GetInstance().DoMSAuctionPay(errSuccess, m_pOwner->GetObjID(), auctionid, llprice);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::ExchangeAddOrder(INT32 currency, INT32 amount, UINT8 type, INT32 price, INT32 count)
{
#ifdef _ROBOT
    return errItemUnknown;
#else
    if (m_pOwner->GetMoveState()==CMS_STALL) return errItemStall;
    if (m_pOwner->GetTrade()->IsTrading()) return errItemTrading;
    if ((type!=1 && type!=2) || price<=0 || count<=0 || INT64(count)*10000>2000000000 || INT64(price)*count>2000000000) return errItemCannotUse;
    const auto expected=type==1 ? MONEYTYPE_04 : MONEYTYPE_02;
    if (currency!=expected || amount!=(type==1 ? price*count : count*10000)) return errItemCannotUse;
    if (GetMoney(MONEYTYPE_02,TRUE)<INT64(EXCHANGE_FEE)+(currency==MONEYTYPE_02 ? amount : 0)) return errItemNotEnoughMoneytype02;
    if (currency==MONEYTYPE_04 && GetMoney(currency,TRUE)<amount) return errRealMoneyBuyNotEnoughMoney;
    const auto debited=SubMoney(currency,amount,MONEYLOG_EXCHANGE,0);
    if (debited!=errSuccess) return debited;
    const auto fee=SubMoney(MONEYTYPE_02,EXCHANGE_FEE,MONEYLOG_EXCHANGE_FEE,0);
    if (fee!=errSuccess) {AddMoney(currency,amount,MONEYLOG_EXCHANGE,0);return fee;}
    // Success is sent only after the authoritative wallet has been debited.
    if (!CCliMessageHandler::GetInstance().DoMSExchangeAddOrder(errSuccess,m_pOwner->GetObjID(),currency,amount,type,price,count)) {
        AddMoney(currency,amount,MONEYLOG_EXCHANGE,0);
        AddMoney(MONEYTYPE_02,EXCHANGE_FEE,MONEYLOG_EXCHANGE_FEE,0);
        return errBillingSystemError;
    }
    return errSuccess;
#endif
}

INT32 CItemBag::DeleteItemPos(UINT8 conslot, UINT8 itemslot, INT16 itemcount, EItemLog reason, UINT64 qwUserDefinedID)
{
    INT32 nResult = errItemUnknown;
    INT32 nRetCode = 0;
    ConIt it;
    Item* item = NULL;

    LOG_PROCESS_ERROR_RET_CODE(itemcount >= 0, errItemUnknown);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);

    it = m_cons[conslot].find(itemslot);
    if (it == m_cons[conslot].end())
        return errItemNotFound;

    item = it->second;

    if (item->m_pTemplate->m_byDurType == DURTYPE_STACK)
    {
        LOG_PROCESS_ERROR_RET_CODE(itemcount <= item->m_iteminfo.m_nCurDur, errItemUnknown);

        item->m_iteminfo.m_nCurDur -= itemcount;
        if (item->m_iteminfo.m_nCurDur <= 0)
        {
#ifndef _ROBOT
            CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner, conslot, itemslot);

            if (item->m_pTemplate->m_byLog)
            {
                CCliMessageHandler::GetInstance().DoDLLogItem(
                    m_pOwner->GetObjID(),
                    m_pOwner->GetServerGroup(),
                    item->m_iteminfo.m_llGuid,
                    item->m_pTemplate->m_nTemplateID,
                    itemcount,
                    reason,
                    ITEMACTION_DEL,
                    0);
            }

            if (item->m_pTemplate->m_byStat)
            {
                CCliMessageHandler::GetInstance().DoDLStatItem(
                    m_pOwner->GetServerGroup(),
                    item->m_pTemplate->m_nTemplateID,
                    itemcount,
                    0);
            }
#endif // _ROBOT

            BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(item);
            LOG_CHECK_ERROR(bItemRet);
            m_cons[conslot].erase(it);
        }
        else
        {
#ifndef _ROBOT
            CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);

            if (item->m_pTemplate->m_byLog)
            {
                CCliMessageHandler::GetInstance().DoDLLogItem(
                    m_pOwner->GetObjID(),
                    m_pOwner->GetServerGroup(),
                    item->m_iteminfo.m_llGuid,
                    item->m_pTemplate->m_nTemplateID,
                    itemcount,
                    reason,
                    ITEMACTION_DEC,
                    qwUserDefinedID);
            }

            if (item->m_pTemplate->m_byStat)
            {
                CCliMessageHandler::GetInstance().DoDLStatItem(
                    m_pOwner->GetServerGroup(),
                    item->m_pTemplate->m_nTemplateID,
                    itemcount,
                    0);
            }
#endif _ROBOT
        }
    }
    else
    {
        LOG_PROCESS_ERROR_RET_CODE(itemcount == 1, errItemUnknown);

#ifndef _ROBOT
        CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner, conslot, itemslot);

        if (item->m_pTemplate->m_byLog)
        {
            CCliMessageHandler::GetInstance().DoDLLogItem(
                m_pOwner->GetObjID(),
                m_pOwner->GetServerGroup(),
                item->m_iteminfo.m_llGuid,
                item->m_pTemplate->m_nTemplateID,
                itemcount,
                reason,
                ITEMACTION_DEL,
                0);
        }

        if (item->m_pTemplate->m_byStat)
        {
            CCliMessageHandler::GetInstance().DoDLStatItem(
                m_pOwner->GetServerGroup(),
                item->m_pTemplate->m_nTemplateID,
                itemcount,
                0);
        }

        cqyh::appearance::EquipmentVisualChanged(m_pOwner,conslot,itemslot);
        if (conslot == CONSLOT_EQUIPPED && itemslot < NES_VISIBLE_TOTAL)
            CCliMessageHandler::GetInstance().DoSyncRoleAvatar(m_pOwner, conslot, itemslot, 0, 0);
#endif // _ROBOT

        if ((conslot == CONSLOT_EQUIPPED || (conslot==CONSLOT_RECOVER && item->m_pTemplate->m_byType==ITEMTYPE_EQUIP)) && item->m_iteminfo.m_nCurDur > 0)
            item->OnUnEquip(m_pOwner, conslot==CONSLOT_RECOVER?0:EquipmentRefineLevel(itemslot), m_pOwner->GetClass(), conslot==CONSLOT_RECOVER?NES_WARGEAR:itemslot);
        BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(item);
        LOG_CHECK_ERROR(bItemRet);
        m_cons[conslot].erase(it);
    }

    CheckWeight();

    return errSuccess;

Exit0:
    return nResult;
}

INT32 CItemBag::DeleteItemId(INT32 itemid, INT16 itemcount, EItemLog reason, BOOL includebank, UINT64 qwUserDefinedID)
{
    if (m_pOwner->GetMoveState() == CMS_STALL)
        return errItemStall;

    if (itemcount < 0) return errItemUnknown;
    if (itemcount == 0) return errSuccess;
    // Ordinary and resource bags are both carried inventory. Check the full
    // quantity first so an insufficient request never consumes a partial set.
    if (GetItemCount(itemid,includebank) < itemcount) return errItemNotEnough;
    const UINT8 containers[] = {CONSLOT_DEFAULT, CONSLOT_RESOURCE, CONSLOT_BANK};
    for (const UINT8 i : containers)
    {
        if (i==CONSLOT_BANK && !includebank) continue;
        Container& con = m_cons[i];
        for (ConIt it = con.begin(); it != con.end();)
        {
            Item* item = it->second;
            if (it->first < m_con_sizes[i] && item->m_pTemplate->m_nTemplateID == itemid)
            {
                INT32 findcount = 1;
                if (item->m_pTemplate->m_byDurType == DURTYPE_STACK)
                    findcount = item->m_iteminfo.m_nCurDur;
                if (findcount <= 0) { ++it; continue; }

                if (itemcount <= findcount)
                {
                    INT32 nRetCode = DeleteItemPos(i, it->first, itemcount, reason, qwUserDefinedID);
                    LOG_CHECK_ERROR(nRetCode == errSuccess);
                    return nRetCode;
                }
                else
                {
                    UINT8 itemslot = it->first;
                    ++it;
                    INT32 nRetCode = DeleteItemPos(i, itemslot, findcount, reason, qwUserDefinedID);
                    LOG_CHECK_ERROR(nRetCode == errSuccess);
                    if (nRetCode != errSuccess) return nRetCode;
                    itemcount -= findcount;

                    continue;
                }
            }
            ++it;
        }
    }

    return errItemNotEnough;
}

INT32 CItemBag::RemoveItem(UINT8 conslot, UINT8 itemslot, EItemLog reason)
{
    // Only trade may call this method: remove the item without destroying the object because it is transferred to another player
    INT32 nResult = errItemUnknown;
    INT32 nRetCode = 0;
    Item* item = GetItem(conslot, itemslot);

    LOG_PROCESS_ERROR_RET_CODE(item, errItemNotFound);

#ifndef _ROBOT
    CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner, conslot, itemslot);

    if (item->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLLogItem(
            m_pOwner->GetObjID(),
            m_pOwner->GetServerGroup(),
            item->m_iteminfo.m_llGuid,
            item->m_pTemplate->m_nTemplateID,
            item->m_pTemplate->m_byDurType == DURTYPE_STACK ? item->m_iteminfo.m_nCurDur : 1,
            reason,
            ITEMACTION_DEL,
            0);
    }

    if (item->m_pTemplate->m_byStat)
    {
        CCliMessageHandler::GetInstance().DoDLStatItem(
            m_pOwner->GetServerGroup(),
            item->m_pTemplate->m_nTemplateID,
            item->m_pTemplate->m_byDurType == DURTYPE_STACK ? item->m_iteminfo.m_nCurDur : 1,
            0);
    }
#endif  // _ROBOT
    m_cons[conslot].erase(itemslot);

    if (conslot == CONSLOT_EQUIPPED && item->m_iteminfo.m_nCurDur > 0)
        item->OnUnEquip(m_pOwner, conslot==CONSLOT_RECOVER?0:EquipmentRefineLevel(itemslot), m_pOwner->GetClass(), conslot==CONSLOT_RECOVER?NES_WARGEAR:itemslot);

    CheckWeight();

    return errSuccess;

Exit0:
    return nResult;
}

INT16 CItemBag::GetItemCount(INT32 itemid, BOOL includebank/*=FALSE*/) const
{
    INT32 itemcount = 0;
    const UINT8 containers[] = {CONSLOT_DEFAULT, CONSLOT_RESOURCE, CONSLOT_BANK};
    for (const UINT8 i : containers)
    {
        if (i==CONSLOT_BANK && !includebank) continue;
        const Container& con = m_cons[i];
        for (Container::const_iterator it = con.begin(); it != con.end(); ++it)
        {
            const Item* item = it->second;
            if (it->first < m_con_sizes[i] && item->m_pTemplate->m_nTemplateID == itemid)
            {
                const INT32 count=item->m_pTemplate->m_byDurType==DURTYPE_STACK
                    ? (std::max)(0,item->m_iteminfo.m_nCurDur) : 1;
                // The public API accepts/returns INT16, while three resource
                // pages can hold far more. Saturate instead of wrapping below0.
                if (count >= 32767-itemcount) return 32767;
                itemcount += count;
            }
        }
    }

    return static_cast<INT16>(itemcount);
}

UINT32 CItemBag::GetFreeSlots(UINT8 conslot)
{
    LOG_PROCESS_ERROR(conslot < CONSLOT_COUNT);
    LOG_PROCESS_ERROR(m_cons[conslot].size() <= m_con_sizes[conslot]);

    return (UINT32)(m_con_sizes[conslot] - m_cons[conslot].size());

Exit0:
    return 0;
}

UINT32 CItemBag::GetUsedSlotCount(UINT8 conslot)
{
    LOG_PROCESS_ERROR(conslot < CONSLOT_COUNT);

    return (UINT32)m_cons[conslot].size();
Exit0:
    return 0;
}

void CItemBag::LoseItemOnDeath(BOOL is_player)
{
    Item* drop_items[256];
    INT32 total_drop_count = 0;

    //The following values specify maximum drop counts and selected drops for ordinary inventory items, valuable inventory items, and equipped items; actual drop chances vary by item
    std::vector<Item*> items_to_be_dropped[3];

    UINT8 name_color = m_pOwner->GetNameColor();
    const PK_DROP_COUNT_DATA* pk_drop_data = CDataManager<PK_DROP_COUNT_DATA>::GetInstance().GetData(m_pOwner->GetLevel());
    LOG_PROCESS_ERROR(pk_drop_data);

    if (m_dwFirstDeathTime == 0 || m_dwFirstDeathTime + 600000 < CGameWorld::GetInstance().GetGameTime())
    {
        m_dwFirstDeathTime = CGameWorld::GetInstance().GetGameTime();
        m_dwDeathCountFromFirst = 0;
    }
    else
    {
        m_dwDeathCountFromFirst++;
    }

    if (m_dwDeathCountFromFirst >= 50)
    {
        //If a player dies in PvP more than 50 times in 10 minutes, randomly drop one allowlist-protected item from equipment or inventory.
        std::vector<Item*> protected_items;

        for (ConIt it = m_cons[CONSLOT_DEFAULT].begin(); it != m_cons[CONSLOT_DEFAULT].end(); it++)
        {
            Item* item = it->second;
            if (item->m_pTemplate->m_bPkDrop == PKDROP_NOT_DROP && item->m_iteminfo.m_byBindType != BINDTYPE_BINDED)
            {
                protected_items.push_back(item);
                //debug
                if (item->m_iteminfo.m_byConSlot != CONSLOT_DEFAULT || item->m_iteminfo.m_byItemSlot != it->first)
                {
                    CRI("ItemPos Error: %d, %d, %d, %d, %d", item->m_iteminfo.m_nTemplateID, item->m_iteminfo.m_byConSlot, item->m_iteminfo.m_byItemSlot, CONSLOT_DEFAULT, it->first);
                }
            }
        }
        for (ConIt it = m_cons[CONSLOT_EQUIPPED].begin(); it != m_cons[CONSLOT_EQUIPPED].end(); it++)
        {
            Item* item = it->second;
            if (item->m_pTemplate->m_bPkDrop == PKDROP_NOT_DROP && item->m_iteminfo.m_byBindType != BINDTYPE_BINDED)
            {
                protected_items.push_back(item);
                //debug
                if (item->m_iteminfo.m_byConSlot != CONSLOT_EQUIPPED || item->m_iteminfo.m_byItemSlot != it->first)
                {
                    CRI("ItemPos Error: %d, %d, %d, %d, %d", item->m_iteminfo.m_nTemplateID, item->m_iteminfo.m_byConSlot, item->m_iteminfo.m_byItemSlot, CONSLOT_EQUIPPED, it->first);
                }
            }
        }

        if (protected_items.size() > 0)
        {
            Item* item = protected_items[g_Random((INT32)protected_items.size())];
            drop_items[total_drop_count++] = item;
        }
    }

    if (m_dwLastDeathTime && m_dwLastDeathTime + pk_drop_data->m_nProtectTime / GAME_FPS >= CGameWorld::GetInstance().GetGameTime())
    {
        //Prevent one drop during the protection period
        m_dwLastDeathTime = 0;
    }
    else
    {
        m_dwLastDeathTime = CGameWorld::GetInstance().GetGameTime();

        for (ConIt it = m_cons[CONSLOT_DEFAULT].begin(); it != m_cons[CONSLOT_DEFAULT].end(); it++)
        {
            Item* item = it->second;
            //debug
            if (item->m_iteminfo.m_byConSlot != CONSLOT_DEFAULT || item->m_iteminfo.m_byItemSlot != it->first)
            {
                CRI("ItemPos Error: %d, %d, %d, %d, %d", item->m_iteminfo.m_nTemplateID, item->m_iteminfo.m_byConSlot, item->m_iteminfo.m_byItemSlot, CONSLOT_DEFAULT, it->first);
            }
            if (item->m_iteminfo.m_byBindType != BINDTYPE_BINDED)
            {
                if (item->m_pTemplate->m_bPkDrop == PKDROP_MUST_DROP)
                {
                    drop_items[total_drop_count++] = item;
                    if (total_drop_count >= 256)
                        break;
                }
                else if (item->m_pTemplate->m_byExpensiveItem)
                    items_to_be_dropped[1].push_back(item);
                else
                    items_to_be_dropped[0].push_back(item);
            }
        }

        if (total_drop_count < 256)
        {
            for (ConIt it = m_cons[CONSLOT_EQUIPPED].begin(); it != m_cons[CONSLOT_EQUIPPED].end(); it++)
            {
                Item* item = it->second;
                //debug
                if (item->m_iteminfo.m_byConSlot != CONSLOT_EQUIPPED || item->m_iteminfo.m_byItemSlot != it->first)
                {
                    CRI("ItemPos Error: %d, %d, %d, %d, %d", item->m_iteminfo.m_nTemplateID, item->m_iteminfo.m_byConSlot, item->m_iteminfo.m_byItemSlot, CONSLOT_EQUIPPED, it->first);
                }
                if (item->m_iteminfo.m_byBindType != BINDTYPE_BINDED)
                {
                    if (item->m_pTemplate->m_bPkDrop == PKDROP_MUST_DROP)
                    {
                        drop_items[total_drop_count++] = item;
                        if (total_drop_count >= 256)
                            break;
                    }
                    else
                        items_to_be_dropped[2].push_back(item);
                }
            }
        }

        for (INT32 i = 0; i < 3; i++)
        {
            if (total_drop_count < 256)
            {
                INT32 this_type_count = 0;

                // std::random_shuffle was removed in C++17: Fisher-Yates with the game's own random generator
                for (size_t k = items_to_be_dropped[i].size(); k > 1; k--)
                    std::swap(items_to_be_dropped[i][k - 1], items_to_be_dropped[i][g_Random((UINT32)k)]);

                for (std::vector<Item*>::iterator it = items_to_be_dropped[i].begin(); it != items_to_be_dropped[i].end(); it++)
                {
                    Item* item = (*it);
                    if (g_Random(10000) < _GetPkDropChance(item, is_player, name_color))
                    {
                        drop_items[total_drop_count++] = item;
                        if (total_drop_count >= 256)
                            break;

                        this_type_count++;
                        if (this_type_count >= pk_drop_data->m_nMaxDropCount[i][name_color])
                            break;
                    }
                }
            }
        }
    }

    if (total_drop_count > 0)
    {
        for (INT32 i = 0; i < total_drop_count; i++)
        {
            Item* drop_item = drop_items[i];

            if (drop_item->m_iteminfo.m_byConSlot == CONSLOT_EQUIPPED && drop_item->m_iteminfo.m_nCurDur > 0)
            {
                drop_item->OnUnEquip(m_pOwner, EquipmentRefineLevel(drop_item->m_iteminfo.m_byItemSlot), m_pOwner->GetClass(), drop_item->m_iteminfo.m_byItemSlot);
            }

            //debug
            if (GetItem(drop_item->m_iteminfo.m_byConSlot, drop_item->m_iteminfo.m_byItemSlot) != drop_item)
            {
                Item* strange_item = GetItem(drop_item->m_iteminfo.m_byConSlot, drop_item->m_iteminfo.m_byItemSlot);
                CRI("ItemPos Error 1: %d, %d, %d", drop_item->m_iteminfo.m_nTemplateID, drop_item->m_iteminfo.m_byConSlot, drop_item->m_iteminfo.m_byItemSlot);
                
                if (strange_item)
                    CRI("ItemPos Error 2: %d, %d, %d", strange_item->m_iteminfo.m_nTemplateID, strange_item->m_iteminfo.m_byConSlot, strange_item->m_iteminfo.m_byItemSlot);
            }

            m_cons[drop_item->m_iteminfo.m_byConSlot].erase(drop_item->m_iteminfo.m_byItemSlot);

#ifndef _ROBOT
            CCliMessageHandler::GetInstance().DoSendLosePkItem(m_pOwner, drop_item);
            CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner, drop_item->m_iteminfo.m_byConSlot, drop_item->m_iteminfo.m_byItemSlot);

            if (drop_item->m_pTemplate->m_byLog)
            {
                CCliMessageHandler::GetInstance().DoDLLogItem(
                    m_pOwner->GetObjID(),
                    m_pOwner->GetServerGroup(),
                    drop_item->m_iteminfo.m_llGuid,
                    drop_item->m_pTemplate->m_nTemplateID,
                    drop_item->m_pTemplate->m_byDurType == DURTYPE_STACK ? drop_item->m_iteminfo.m_nCurDur : 1,
                    ITEMLOG_DEATH,
                    ITEMACTION_DEL,
                    0);
            }

            if (drop_item->m_pTemplate->m_byStat)
            {
                CCliMessageHandler::GetInstance().DoDLStatItem(
                    m_pOwner->GetServerGroup(),
                    drop_item->m_pTemplate->m_nTemplateID,
                    drop_item->m_pTemplate->m_byDurType == DURTYPE_STACK ? drop_item->m_iteminfo.m_nCurDur : 1,
                    0);
            }
#endif // _ROBOT
        }
        CDropGenerator::GetInstance().GeneratePKDrops(drop_items, total_drop_count, m_pOwner->GetScene(), m_pOwner->GetX(), m_pOwner->GetY(), m_pOwner->GetZ(), m_pOwner->GetObjID());

        m_pOwner->GetAchievementList().AddVariable(avdDropItemBeKilled, total_drop_count);
    }

Exit0:
    return;
}

void CItemBag::DestroyItemOnDeath()
{
    for (ConIt it = m_cons[CONSLOT_EQUIPPED].begin(); it != m_cons[CONSLOT_EQUIPPED].end();)
    {
        Item* item = it->second;
        if (((const EQUIP_DATA*)item->m_pTemplate)->m_byDestroyOnDeath)
        {
#ifndef _ROBOT
            CCliMessageHandler::GetInstance().DoSendDestroyDeathItem(m_pOwner, item);
            CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner, CONSLOT_EQUIPPED, it->first);

            if (item->m_pTemplate->m_byLog)
            {
                CCliMessageHandler::GetInstance().DoDLLogItem(
                    m_pOwner->GetObjID(),
                    m_pOwner->GetServerGroup(),
                    item->m_iteminfo.m_llGuid,
                    item->m_pTemplate->m_nTemplateID,
                    1,
                    ITEMLOG_DEATH,
                    ITEMACTION_DEL,
                    0);
            }

            if (item->m_pTemplate->m_byStat)
            {
                CCliMessageHandler::GetInstance().DoDLStatItem(
                    m_pOwner->GetServerGroup(),
                    item->m_pTemplate->m_nTemplateID,
                    1,
                    0);
            }
#endif // _ROBOT

            if (item->m_iteminfo.m_nCurDur > 0)
                item->OnUnEquip(m_pOwner, EquipmentRefineLevel(item->m_iteminfo.m_byItemSlot), m_pOwner->GetClass(), item->m_iteminfo.m_byItemSlot);
            BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(item);
            LOG_CHECK_ERROR(bItemRet);
            m_cons[CONSLOT_EQUIPPED].erase(it++);
        }
        else
            ++it;
    }
}

struct CmpItem
{
    bool operator()(const Item* item1, const Item* item2) const
    {
        if (item1->m_pTemplate->m_byType != item2->m_pTemplate->m_byType)
            return item1->m_pTemplate->m_byType < item2->m_pTemplate->m_byType;

        if (item1->m_pTemplate->m_bySubType != item2->m_pTemplate->m_bySubType)
            return item1->m_pTemplate->m_bySubType < item2->m_pTemplate->m_bySubType;

        if (item1->m_iteminfo.m_nTemplateID != item2->m_iteminfo.m_nTemplateID)
            return item1->m_iteminfo.m_nTemplateID < item2->m_iteminfo.m_nTemplateID;

        return item1->m_iteminfo.m_llGuid < item2->m_iteminfo.m_llGuid;
    }
};

INT32 CItemBag::OrganizeBag(UINT8 conslot)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else
    INT32 nResult = errItemUnknown;
    std::vector<Item*> items;
    UINT8 itemslot = 0;

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR(CGameWorld::GetInstance().GetGameTime() - m_dwLastOrganizeTime >= 10);
    LOG_PROCESS_ERROR(conslot == CONSLOT_DEFAULT || conslot == CONSLOT_BANK || conslot == CONSLOT_RESOURCE);

    m_dwLastOrganizeTime = CGameWorld::GetInstance().GetGameTime();

    for (ConIt it = m_cons[conslot].begin(); it != m_cons[conslot].end(); ++it)
    {
        items.push_back(it->second);
    }
    m_cons[conslot].clear();

    std::sort(items.begin(), items.end(), CmpItem());

    for (UINT16 i = 0; i < items.size();)
    {
        Item* srcitem = items[i];
        bool erased = false;
        if (srcitem->m_pTemplate->m_byDurType == DURTYPE_STACK)
        {
            for (UINT16 j = 0; j < i; j++)
            {
                Item* dstitem = items[j];
                if (dstitem->m_pTemplate == srcitem->m_pTemplate &&
                    dstitem->m_iteminfo.m_byBindType == srcitem->m_iteminfo.m_byBindType &&
                    dstitem->m_iteminfo.m_nCurDur < dstitem->m_pTemplate->m_nDur)
                {
                    if (dstitem->m_iteminfo.m_nCurDur + srcitem->m_iteminfo.m_nCurDur <= dstitem->m_pTemplate->m_nDur)
                    {
                        dstitem->m_iteminfo.m_nCurDur += srcitem->m_iteminfo.m_nCurDur;

                        if (srcitem->m_pTemplate->m_byLog)
                        {
                            CCliMessageHandler::GetInstance().DoDLLogItem(
                                m_pOwner->GetObjID(),
                                m_pOwner->GetServerGroup(),
                                srcitem->m_iteminfo.m_llGuid,
                                srcitem->m_pTemplate->m_nTemplateID,
                                srcitem->m_iteminfo.m_nCurDur,
                                ITEMLOG_ORGANIZE_BAG,
                                ITEMACTION_DEL,
                                dstitem->m_iteminfo.m_llGuid);

                            CCliMessageHandler::GetInstance().DoDLLogItem(
                                m_pOwner->GetObjID(),
                                m_pOwner->GetServerGroup(),
                                dstitem->m_iteminfo.m_llGuid,
                                dstitem->m_pTemplate->m_nTemplateID,
                                srcitem->m_iteminfo.m_nCurDur,
                                ITEMLOG_ORGANIZE_BAG,
                                ITEMACTION_INC,
                                srcitem->m_iteminfo.m_llGuid);
                        }

                        BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(srcitem);
                        LOG_CHECK_ERROR(bItemRet);
                        items.erase(items.begin() + i);
                        erased = true;
                        break;
                    }
                    else
                    {
                        INT32 real_count = dstitem->m_pTemplate->m_nDur - dstitem->m_iteminfo.m_nCurDur;
                        srcitem->m_iteminfo.m_nCurDur -= real_count;
                        dstitem->m_iteminfo.m_nCurDur += real_count;

                        if (srcitem->m_pTemplate->m_byLog)
                        {
                            CCliMessageHandler::GetInstance().DoDLLogItem(
                                m_pOwner->GetObjID(),
                                m_pOwner->GetServerGroup(),
                                srcitem->m_iteminfo.m_llGuid,
                                srcitem->m_pTemplate->m_nTemplateID,
                                real_count,
                                ITEMLOG_ORGANIZE_BAG,
                                ITEMACTION_DEC,
                                dstitem->m_iteminfo.m_llGuid);

                            CCliMessageHandler::GetInstance().DoDLLogItem(
                                m_pOwner->GetObjID(),
                                m_pOwner->GetServerGroup(),
                                dstitem->m_iteminfo.m_llGuid,
                                dstitem->m_pTemplate->m_nTemplateID,
                                real_count,
                                ITEMLOG_ORGANIZE_BAG,
                                ITEMACTION_INC,
                                srcitem->m_iteminfo.m_llGuid);
                        }
                    }
                }
            }
        }
        if (!erased)
            i++;
    }

    std::sort(items.begin(), items.end(), CmpItem());

    for (std::vector<Item*>::iterator it = items.begin(); it != items.end(); ++it)
    {
        Item* item = *it;
        item->SetPos(conslot, itemslot);
        m_cons[conslot][itemslot] = item;
        itemslot++;
    }

    if (CCliMessageHandler::GetInstance().DoSyncItemBag(m_pOwner))
        WarehouseMoveBursts().erase(this);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

// Set weapon luck directly (not an increment)
void CItemBag::SetWeaponLuck(INT8 v)
{
#ifndef _ROBOT
    INT8 new_luck = 0;
    INT8 current_luck = 0;
    Item* weapon = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    LOG_PROCESS_ERROR(weapon);

    current_luck = weapon->m_iteminfo.m_byLuck;

    new_luck = weapon->m_iteminfo.m_byLuck = v;
    LOG_PROCESS_ERROR(new_luck >= -9 && new_luck <= 9);

    CCliMessageHandler::GetInstance().DoSendLuckOilResult(m_pOwner, v);
    {char text[192];cqyh::user_feedback::Luck(text,sizeof(text),current_luck,new_luck);m_pOwner->Say(m_pOwner->GetObjID(),cltNormal,text);}

    if (current_luck != new_luck)
    {
        m_pOwner->GetAttrList().SetAttrBase(m_pOwner, catLuck, new_luck);
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, weapon);

        if (weapon->m_pTemplate->m_byLog)
        {
            CCliMessageHandler::GetInstance().DoDLChangeItem(
                m_pOwner->GetServerGroup(),
                m_pOwner->GetObjID(),
                ITEMLOG_LUCK_OIL,
                weapon->m_iteminfo);
        }
    }

    // Additional code - reset blessing oil node
    m_pOwner->ResetLuckRootCount();
    m_pOwner->NotifyRole_LuckRootCount();

Exit0:
    return;

#endif // _ROBOT
}

// Increase weapon luck (a negative value decreases it)
void CItemBag::IncreaseWeaponLuck(INT8 v)
{
#ifndef _ROBOT
    INT8 new_luck = 0;
    Item* weapon = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    LOG_PROCESS_ERROR(weapon);

    new_luck = weapon->m_iteminfo.m_byLuck + v;
    LOG_PROCESS_ERROR(new_luck >= -9 && new_luck <= 9);

    CCliMessageHandler::GetInstance().DoSendLuckOilResult(m_pOwner, v);
    {char text[192];cqyh::user_feedback::Luck(text,sizeof(text),new_luck - v,new_luck);m_pOwner->Say(m_pOwner->GetObjID(),cltNormal,text);}

    weapon->m_iteminfo.m_byLuck = new_luck;
    if (v)
    {
        m_pOwner->GetAttrList().SetAttrBase(m_pOwner, catLuck, new_luck);
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, weapon);

        if (weapon->m_pTemplate->m_byLog)
        {
            CCliMessageHandler::GetInstance().DoDLChangeItem(
                m_pOwner->GetServerGroup(),
                m_pOwner->GetObjID(),
                ITEMLOG_LUCK_OIL,
                weapon->m_iteminfo);
        }
    }

    // Additional code - increment blessing oil node
    m_pOwner->IncLuckRootCount();
    m_pOwner->NotifyRole_LuckRootCount();

Exit0:
    return;

#endif // _ROBOT
}

void CItemBag::DecreaseWeaponLuck()
{
#ifndef _ROBOT
    //If the killed player has fewer than 100 PvP points, there is a 20% chance of losing one luck point.
    Item* item = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    if (item && item->m_iteminfo.m_byLuck > -9 && g_Random(100) < 20)
    {
        item->m_iteminfo.m_byLuck--;
        m_pOwner->GetAttrList().SetAttrBase(m_pOwner, catLuck, item->m_iteminfo.m_byLuck);
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);

        if (item->m_pTemplate->m_byLog)
        {
            CCliMessageHandler::GetInstance().DoDLChangeItem(
                m_pOwner->GetServerGroup(),
                m_pOwner->GetObjID(),
                ITEMLOG_DEATH,
                item->m_iteminfo);
        }
    }

#endif // _ROBOT
}

INT32 CItemBag::TransferItemTo(CItemBag* dstbag, Item* item, INT16 itemcount, EItemLog reason)
{
#ifdef _ROBOT
    return errItemUnknown;
#else

    INT32 nRetCode = errUnknownError;
    UINT8 old_conslot = 0;
    UINT8 old_itemslot = 0;

    LOG_PROCESS_ERROR(dstbag);
    LOG_PROCESS_ERROR(this != dstbag);
    LOG_PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(m_pOwner);
    LOG_PROCESS_ERROR(item->m_pTemplate);

    old_conslot = item->m_iteminfo.m_byConSlot;
    old_itemslot = item->m_iteminfo.m_byItemSlot;
    LOG_PROCESS_ERROR(GetItem(old_conslot, old_itemslot) == item);

    if (item->m_pTemplate->m_byDurType == DURTYPE_STACK && itemcount < item->m_iteminfo.m_nCurDur)
    {
        Item* newitem = CItemMgr::GetInstance().CopyItem(item);
        LOG_PROCESS_ERROR(newitem);
        newitem->m_iteminfo.m_nCurDur = itemcount;

        nRetCode = dstbag->AddItem(newitem, reason, m_pOwner->GetObjID());
        if (nRetCode == errSuccess)
        {
            item->m_iteminfo.m_nCurDur -= itemcount;
            CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);
            CheckWeight();

            if (item->m_pTemplate->m_byLog)
            {
                CCliMessageHandler::GetInstance().DoDLLogItem(
                    m_pOwner->GetObjID(),
                    m_pOwner->GetServerGroup(),
                    item->m_iteminfo.m_llGuid,
                    item->m_pTemplate->m_nTemplateID,
                    itemcount,
                    reason,
                    ITEMACTION_DEC,
                    dstbag->GetOwner()->GetObjID());
            }
        }
        else
        {
            BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(newitem);
            LOG_CHECK_ERROR(bItemRet);
        }

        return nRetCode;
    }
    else
    {
        if (item->m_pTemplate->m_byDurType == DURTYPE_STACK)
            LOG_PROCESS_ERROR(itemcount == item->m_iteminfo.m_nCurDur);
        else
            LOG_PROCESS_ERROR(itemcount == 1);

        nRetCode = dstbag->AddItem(item, reason, m_pOwner->GetObjID());
        if (nRetCode == errSuccess)
        {
            m_cons[old_conslot].erase(old_itemslot);
            CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner, old_conslot, old_itemslot);
            CheckWeight();

            if (item->m_pTemplate->m_byLog)
            {
                CCliMessageHandler::GetInstance().DoDLLogItem(
                    m_pOwner->GetObjID(),
                    m_pOwner->GetServerGroup(),
                    item->m_iteminfo.m_llGuid,
                    item->m_pTemplate->m_nTemplateID,
                    itemcount,
                    reason,
                    ITEMACTION_DEL,
                    dstbag->GetOwner()->GetObjID());
            }
        }
        return nRetCode;
    }

Exit0:
    return errItemUnknown;

#endif // _ROBOT
}

void CItemBag::OnDisArm()
{

}

void CItemBag::OnDisArmFinish()
{

}

void CItemBag::LoseWeaponDur()
{
    Item* weapon = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    if (weapon && weapon->m_iteminfo.m_nCurDur > 0)
    {
        _LoseDur(weapon, g_Random(0, 5) + 2 - ((const EQUIP_DATA*)(weapon->m_pTemplate))->m_byEquipStrength, ITEMLOG_ATTACK);
    }
}

BOOL CItemBag::LoseMineDur(INT32 nItemID)
{
    Item* weapon = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    PROCESS_ERROR(weapon);
    PROCESS_ERROR(weapon->m_iteminfo.m_nCurDur > 0);
    PROCESS_ERROR(weapon->m_pTemplate->m_nTemplateID == nItemID);

    _LoseDur(weapon, g_Random(0, 15) + 5, ITEMLOG_MINE);

    return TRUE;
Exit0:
    return FALSE;
}

void CItemBag::LoseArmorDur(INT32 damage)
{
    for (CConIt it = m_cons[CONSLOT_EQUIPPED].begin(); it != m_cons[CONSLOT_EQUIPPED].end(); ++it)
    {
        if (it->second->m_pTemplate->m_byDurType != DURTYPE_EQUIP)
            continue;
        if (it->first == NES_BODY || g_Random(8) == 0)
        {
            _LoseDur(it->second, damage, ITEMLOG_ATTACK);
        }
    }
}

void CItemBag::LoseAllDur(INT32 nPercent, EItemLog reason)
{
    for (INT32 nIndex = NES_MAIN_HAND; nIndex < NES_TOTAL; nIndex++)
    {
        Item* item = GetItem(CONSLOT_EQUIPPED, nIndex);
        if (item)
        {
            INT32 nDropDur = item->m_iteminfo.m_nCurDur;

            LOG_CHECK_ERROR(item->m_pTemplate);
            if (item->m_pTemplate)
                nDropDur = item->m_pTemplate->m_nDur * nPercent / 100;

            _LoseDur(item, nDropDur, reason);
        }
    }
}

void CItemBag::LoseHeroWeaponDur()
{
}

void CItemBag::LoseHeroArmorDur()
{
}

void CItemBag::LoseHeroAllDur(INT32 nPercent, EItemLog reason)
{
    for (INT32 nIndex = NES_MAIN_HAND; nIndex < NES_TOTAL; nIndex++)
    {
        Item* item = GetItem(CONSLOT_HERO_EQUIPPED, nIndex);
        if (item)
        {
            INT32 nDropDur = item->m_iteminfo.m_nCurDur;

            LOG_CHECK_ERROR(item->m_pTemplate);
            if (item->m_pTemplate)
                nDropDur = item->m_pTemplate->m_nDur * nPercent / 100;

            _LoseDur(item, nDropDur, reason);
        }
    }

}

UINT8 CItemBag::GetWeaponType()
{
    Item* item = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    if (item)
        return ((EQUIP_DATA*)item->m_pTemplate)->m_byEquipType;
    else
        return WEAPONTYPE_HAND;
}

UINT8 CItemBag::GetHeroWeaponType()
{
    Item* item = GetItem(CONSLOT_HERO_EQUIPPED, NES_MAIN_HAND);
    if (item)
        return ((EQUIP_DATA*)item->m_pTemplate)->m_byEquipType;
    else
        return WEAPONTYPE_HAND;
}

void CItemBag::GetAppearance(INT32 nAvatar[])
{
    memset(nAvatar, 0, sizeof(INT32) * NES_VISIBLE_TOTAL);
    for (Container::const_iterator it = m_cons[CONSLOT_EQUIPPED].begin(); it != m_cons[CONSLOT_EQUIPPED].end(); ++it)
    {
        if (it->first < NES_VISIBLE_TOTAL)
            nAvatar[it->first] = it->second->m_iteminfo.m_nTemplateID;
        else
            break;
    }
}

void CItemBag::GetHeroAppearance(INT32 nAvatar[])
{
    memset(nAvatar, 0, sizeof(INT32) * NES_VISIBLE_TOTAL);
    for (Container::const_iterator it = m_cons[CONSLOT_HERO_EQUIPPED].begin(); it != m_cons[CONSLOT_HERO_EQUIPPED].end(); ++it)
    {
        if (it->first < NES_VISIBLE_TOTAL)
            nAvatar[it->first] = it->second->m_iteminfo.m_nTemplateID;
        else
            break;
    }
}

BOOL CItemBag::EquipItemOnBirth(INT32 itemid, UINT8 itemslot)
{
#ifdef _ROBOT
    return errItemUnknown;
#else

    INT32 nRetCode = 0;
    Item* item = NULL;

    LOG_PROCESS_ERROR(_CheckValidItemPos(CONSLOT_EQUIPPED, itemslot));
    LOG_PROCESS_ERROR(GetItem(CONSLOT_EQUIPPED, itemslot) == NULL);

    item = CItemMgr::GetInstance().GenerateItem(itemid, 1);
    LOG_PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(item->m_pTemplate);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);

    if (item->m_iteminfo.m_byBindType == BINDTYPE_BOE || item->m_iteminfo.m_byBindType == BINDTYPE_BOP)
        item->m_iteminfo.m_byBindType = BINDTYPE_BINDED;

    item->SetPos(CONSLOT_EQUIPPED, itemslot);
    m_cons[CONSLOT_EQUIPPED][itemslot] = item;
    item->OnEquip(m_pOwner, 0, 0, 0);

    if (item->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLLogItem(
            m_pOwner->GetObjID(),
            m_pOwner->GetServerGroup(),
            item->m_iteminfo.m_llGuid,
            item->m_pTemplate->m_nTemplateID,
            1,
            ITEMLOG_CREATE_ROLE,
            ITEMACTION_ADD,
            0);
    }

    if (item->m_pTemplate->m_byStat)
    {
        CCliMessageHandler::GetInstance().DoDLStatItem(
            m_pOwner->GetServerGroup(),
            item->m_pTemplate->m_nTemplateID,
            1,
            1);
    }

    return TRUE;

Exit0:
    return FALSE;

#endif // _ROBOT
}

BOOL CItemBag::EquipHeroItemOnBirth(INT32 itemid, UINT8 itemslot)
{
#ifdef _ROBOT
    return errItemUnknown;
#else

    INT32 nRetCode = 0;
    Item* item = NULL;

    CHero* poHero = m_pOwner->GetHero();
    LOG_PROCESS_ERROR(poHero);

    LOG_PROCESS_ERROR(_CheckValidItemPos(CONSLOT_HERO_EQUIPPED, itemslot));
    LOG_PROCESS_ERROR(GetItem(CONSLOT_HERO_EQUIPPED, itemslot) == NULL);

    item = CItemMgr::GetInstance().GenerateItem(itemid, 1);
    LOG_PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(item->m_pTemplate);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == DURTYPE_EQUIP);

    if (item->m_iteminfo.m_byBindType == BINDTYPE_BOE)
        item->m_iteminfo.m_byBindType = BINDTYPE_BINDED;

    item->SetPos(CONSLOT_HERO_EQUIPPED, itemslot);
    m_cons[CONSLOT_HERO_EQUIPPED][itemslot] = item;
    item->OnEquip(poHero, 0, 0, 0);

    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);

    if (IsAppearance(CONSLOT_HERO_EQUIPPED, itemslot))
        CCliMessageHandler::GetInstance().DoSyncHeroAvatar(m_pOwner, CONSLOT_HERO_EQUIPPED, itemslot, item->m_iteminfo.m_nTemplateID);

    if (item->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLLogItem(
            m_pOwner->GetObjID(),
            m_pOwner->GetServerGroup(),
            item->m_iteminfo.m_llGuid,
            item->m_pTemplate->m_nTemplateID,
            1,
            ITEMLOG_CREATE_HERO,
            ITEMACTION_ADD,
            0);
    }

    if (item->m_pTemplate->m_byStat)
    {
        CCliMessageHandler::GetInstance().DoDLStatItem(
            m_pOwner->GetServerGroup(),
            item->m_pTemplate->m_nTemplateID,
            1,
            1);
    }

    return TRUE;

Exit0:
    return FALSE;

#endif // #ifndef _ROBOT
}

INT64 CItemBag::GetMoney(INT32 moneytype, BOOL use_moneytype01_only/*=FALSE*/) const
{
    INT64 usable_money = 0;

    LOG_PROCESS_ERROR(moneytype > MONEYTYPE_INVALID && moneytype < MONEYTYPE_COUNT);

    usable_money = m_moneys[moneytype];
    LOG_PROCESS_ERROR(usable_money >= 0);

    if (m_moneys_daily_used_limit[moneytype] > 0 && usable_money > m_moneys_daily_used_limit[moneytype] - m_moneys_daily_used[moneytype])
    {
        usable_money = m_moneys_daily_used_limit[moneytype] - m_moneys_daily_used[moneytype];
        if (usable_money < 0)
            usable_money = 0;
    }
    if (m_moneys_weekly_used_limit[moneytype] > 0 && usable_money > m_moneys_weekly_used_limit[moneytype] - m_moneys_weekly_used[moneytype])
    {
        usable_money = m_moneys_weekly_used_limit[moneytype] - m_moneys_weekly_used[moneytype];
        if (usable_money < 0)
            usable_money = 0;
    }

    if (moneytype == MONEYTYPE_01 && !use_moneytype01_only && !m_use_moneytype01_only)
        return usable_money + GetMoney(MONEYTYPE_02);
    else
        return usable_money;

Exit0:
    return 0;
}

INT64 CItemBag::GetMoneyInfo(INT32 moneytype)
{
    LOG_PROCESS_ERROR(moneytype > MONEYTYPE_INVALID && moneytype < MONEYTYPE_COUNT);

    return m_moneys[moneytype];

Exit0:
    return 0;
}

void CItemBag::GetMoneyAllInfo(
    INT64 allMoneys[],
    INT64 allMoneysLimit[],
    INT32 anDailyEarned[],
    INT32 anDailyEarnedLimit[],
    INT32 anDailyUsed[],
    INT32 anDailyUsedLimit[],
    INT32 anWeeklyEarned[],
    INT32 anWeeklyEarnedLimit[],
    INT32 anWeeklyUsed[],
    INT32 anWeeklyUsedLimit[])
{
    memcpy(allMoneys, m_moneys, sizeof(m_moneys));
    memcpy(allMoneysLimit, m_moneys_limit, sizeof(m_moneys_limit));
    memcpy(anDailyEarned, m_moneys_daily_earned, sizeof(m_moneys_daily_earned));
    memcpy(anDailyEarnedLimit, m_moneys_daily_earned_limit, sizeof(m_moneys_daily_earned_limit));
    memcpy(anDailyUsed, m_moneys_daily_used, sizeof(m_moneys_daily_used));
    memcpy(anDailyUsedLimit, m_moneys_daily_used_limit, sizeof(m_moneys_daily_used_limit));
    memcpy(anWeeklyEarned, m_moneys_weekly_earned, sizeof(m_moneys_weekly_earned));
    memcpy(anWeeklyEarnedLimit, m_moneys_weekly_earned_limit, sizeof(m_moneys_weekly_earned_limit));
    memcpy(anWeeklyUsed, m_moneys_weekly_used, sizeof(m_moneys_weekly_used));
    memcpy(anWeeklyUsedLimit, m_moneys_weekly_used_limit, sizeof(m_moneys_weekly_used_limit));
    if (TraceWalletRole(m_pOwner))
        INF("wallet_trace op=sync-wallet role=%u memory13=%lld native13=%lld loading=%d",
            m_pOwner->GetObjID(), static_cast<long long>(m_moneys[13]), static_cast<long long>(allMoneys[13]),
            static_cast<int>(m_pOwner->IsLoading()));
}

INT32 CItemBag::AddMoney(INT32 moneytype, INT32 nCount, EMoneyLog reason, UINT32 dwSourceID)
{
#ifdef _ROBOT
    return errItemUnknown;
#else
    INT32 nResult = errItemUnknown;
    INT32 actual_add = nCount;
    INT32 fcm_loss = 0;
    INT32 daily_limit_loss = 0;
    INT32 weekly_limit_loss = 0;
    INT32 total_limit_loss = 0;

    LOG_PROCESS_ERROR_RET_CODE(moneytype > MONEYTYPE_INVALID && moneytype < MONEYTYPE_COUNT, errItemUnknown);
    LOG_PROCESS_ERROR_RET_CODE(nCount > 0, errItemUnknown);

    if (m_pOwner->GetFcmState() == fcmsNone)
    {
        if (moneytype == MONEYTYPE_01 || moneytype == MONEYTYPE_02)
        {
            CCliMessageHandler::GetInstance().DoDLAddMoney(m_pOwner->GetSessionID(),
                dwSourceID, m_pOwner->GetObjID(), moneytype, actual_add, reason, 0);
            CCliMessageHandler::GetInstance().DoDLSubMoney(m_pOwner->GetSessionID(),
                m_pOwner->GetObjID(), 0, moneytype, actual_add, MONEYLOG_FCM_LOSS, 0);
        }
        return errSuccess;
    }

    if (m_pOwner->GetFcmState() == fcmsHalf)
    {
        actual_add /= 2;
        fcm_loss = nCount - actual_add;
    }

    //redmine #23983
    //Yu Liye: gold obtained by direct trade, stalls, team auctions, or mail does not count toward daily and weekly gain limits
    if (!(moneytype == MONEYTYPE_02 &&
        (reason == MONEYLOG_PLAYER_TRADE ||
            reason == MONEYLOG_PLAYER_STALL ||
            reason == MONEYLOG_TEAM_AUCTION_BONUS ||
            reason == MONEYLOG_TEAM_AUCTION_RETURN ||
            reason == MONEYLOG_GET_MAIL_ATTACH)))
    {
        if (m_moneys_daily_earned_limit[moneytype] > 0 && m_moneys_daily_earned[moneytype] + actual_add > m_moneys_daily_earned_limit[moneytype])
        {
            actual_add = m_moneys_daily_earned_limit[moneytype] - m_moneys_daily_earned[moneytype];
            m_pOwner->ErrorCodeNotify(errItemDailyMoneyExceeded, moneytype, 0);
            daily_limit_loss = nCount - fcm_loss - actual_add;
        }
        if (m_moneys_weekly_earned_limit[moneytype] > 0 && m_moneys_weekly_earned[moneytype] + actual_add > m_moneys_weekly_earned_limit[moneytype])
        {
            actual_add = m_moneys_weekly_earned_limit[moneytype] - m_moneys_weekly_earned[moneytype];
            m_pOwner->ErrorCodeNotify(errItemWeekMoneyExceeded, moneytype, 0);
            weekly_limit_loss = nCount - fcm_loss - daily_limit_loss - actual_add;
        }
    }
    if (m_moneys[moneytype] + actual_add > m_moneys_limit[moneytype])
    {
        actual_add = (INT32)(m_moneys_limit[moneytype] - m_moneys[moneytype]);
        m_pOwner->ErrorCodeNotify(errItemTotalMoneyExceeded, moneytype, 0);
        total_limit_loss = nCount - fcm_loss - daily_limit_loss - weekly_limit_loss - actual_add;
    }
    if (actual_add > 0)
    {
        if (moneytype == MONEYTYPE_ACHIEVEMENTPTS && TraceWalletRole(m_pOwner))
            INF("wallet_trace op=add role=%u type=%d before=%lld after=%lld requested=%d actual=%d reason=%d source=%u loading=%d",
                m_pOwner->GetObjID(), moneytype, static_cast<long long>(m_moneys[moneytype]), static_cast<long long>(m_moneys[moneytype] + actual_add), nCount, actual_add,
                static_cast<int>(reason), dwSourceID, static_cast<int>(m_pOwner->IsLoading()));
        m_moneys[moneytype] += actual_add;

        if (m_moneys_daily_earned_limit[moneytype] > 0)
            m_moneys_daily_earned[moneytype] += actual_add;

        if (m_moneys_weekly_earned_limit[moneytype] > 0)
            m_moneys_weekly_earned[moneytype] += actual_add;

        if (!m_pOwner->IsLoading())
        {
            CCliMessageHandler::GetInstance().DoSendMoneyChange(m_pOwner, moneytype, m_moneys[moneytype],
                m_moneys_daily_earned[moneytype], m_moneys_daily_used[moneytype], m_moneys_weekly_earned[moneytype], m_moneys_weekly_used[moneytype]);
        }
    }

    if (moneytype == MONEYTYPE_01 || moneytype == MONEYTYPE_02)
    {
        CCliMessageHandler::GetInstance().DoDLAddMoney(m_pOwner->GetSessionID(),
            dwSourceID, m_pOwner->GetObjID(), moneytype, nCount, reason, 0);

        if (fcm_loss > 0)
        {
            CCliMessageHandler::GetInstance().DoDLSubMoney(m_pOwner->GetSessionID(),
                m_pOwner->GetObjID(), 0, moneytype, fcm_loss, MONEYLOG_FCM_LOSS, 0);
        }

        if (daily_limit_loss > 0)
        {
            CCliMessageHandler::GetInstance().DoDLSubMoney(m_pOwner->GetSessionID(),
                m_pOwner->GetObjID(), 0, moneytype, daily_limit_loss, MONEYLOG_DAILY_LIMIT_LOSS, 0);
        }

        if (weekly_limit_loss > 0)
        {
            CCliMessageHandler::GetInstance().DoDLSubMoney(m_pOwner->GetSessionID(),
                m_pOwner->GetObjID(), 0, moneytype, weekly_limit_loss, MONEYLOG_WEEKLY_LIMIT_LOSS, 0);
        }

        if (total_limit_loss > 0)
        {
            CCliMessageHandler::GetInstance().DoDLSubMoney(m_pOwner->GetSessionID(),
                m_pOwner->GetObjID(), 0, moneytype, total_limit_loss, MONEYLOG_TOTAL_LIMIT_LOSS, 0);
        }
    }

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::SubMoney(INT32 moneytype, INT32 nCount, EMoneyLog reason, UINT32 dwTargetID)
{
#ifdef _ROBOT
    return errItemUnknown;
#else

    INT32 nRetCode = 0;
    INT32 nResult = errSuccess;
    INT64 usable_money = 0;

    LOG_PROCESS_ERROR(m_pOwner);
    LOG_PROCESS_ERROR_RET_CODE(moneytype > MONEYTYPE_INVALID && moneytype < MONEYTYPE_COUNT, errItemUnknown);
    LOG_PROCESS_ERROR_RET_CODE(nCount >= 0 && nCount <= MAX_MONEY, errItemUnknown);

    usable_money = GetMoney(moneytype, TRUE);
    LOG_PROCESS_ERROR(usable_money >= 0);

    if (moneytype == MONEYTYPE_01 && usable_money < nCount && !m_use_moneytype01_only)
    {
        INT64 usable_moneytype_02 = GetMoney(MONEYTYPE_02, TRUE);
        LOG_PROCESS_ERROR_RET_CODE(usable_money + usable_moneytype_02 >= nCount, errItemNotEnoughMoney);

        if (usable_money > 0)
        {
            m_moneys[moneytype] -= usable_money;

            if (m_moneys_daily_used_limit[moneytype] > 0)
                m_moneys_daily_used[moneytype] += (INT32)usable_money;

            if (m_moneys_weekly_used_limit[moneytype] > 0)
                m_moneys_weekly_used[moneytype] += (INT32)usable_money;

            if (!m_pOwner->IsLoading())
            {
                CCliMessageHandler::GetInstance().DoSendMoneyChange(m_pOwner, moneytype, m_moneys[moneytype],
                    m_moneys_daily_earned[moneytype], m_moneys_daily_used[moneytype], m_moneys_weekly_earned[moneytype], m_moneys_weekly_used[moneytype]);
            }

            CCliMessageHandler::GetInstance().DoDLSubMoney(m_pOwner->GetSessionID(),
                m_pOwner->GetObjID(), dwTargetID, moneytype, (INT)usable_money, reason, 0);
        }

        SubMoney(MONEYTYPE_02, nCount - (INT32)usable_money, reason, 0);
    }
    else
    {
        LOG_PROCESS_ERROR_RET_CODE(usable_money >= nCount, errItemNotEnoughMoney);
        if (moneytype == MONEYTYPE_ACHIEVEMENTPTS && TraceWalletRole(m_pOwner))
            INF("wallet_trace op=sub role=%u type=%d before=%lld requested=%d reason=%d target=%u loading=%d",
                m_pOwner->GetObjID(), moneytype, static_cast<long long>(m_moneys[moneytype]), nCount,
                static_cast<int>(reason), dwTargetID, static_cast<int>(m_pOwner->IsLoading()));
        m_moneys[moneytype] -= nCount;

        if (m_moneys_daily_used_limit[moneytype] > 0)
            m_moneys_daily_used[moneytype] += nCount;

        if (m_moneys_weekly_used_limit[moneytype] > 0)
            m_moneys_weekly_used[moneytype] += nCount;

        CCliMessageHandler::GetInstance().DoSendMoneyChange(m_pOwner, moneytype, m_moneys[moneytype],
            m_moneys_daily_earned[moneytype], m_moneys_daily_used[moneytype], m_moneys_weekly_earned[moneytype], m_moneys_weekly_used[moneytype]);

        if (moneytype == MONEYTYPE_01 || moneytype == MONEYTYPE_02)
        {
            CCliMessageHandler::GetInstance().DoDLSubMoney(m_pOwner->GetSessionID(),
                m_pOwner->GetObjID(), dwTargetID, moneytype, nCount, reason, 0);
        }
    }

Exit0:
    return nResult;

#endif // _ROBOT
}

INT32 CItemBag::SetMoney(INT32 moneytype, INT32 nCount)
{
    LOG_PROCESS_ERROR(moneytype > MONEYTYPE_INVALID && moneytype < MONEYTYPE_COUNT);
    LOG_PROCESS_ERROR(nCount >= 0 && nCount <= MAX_MONEY);
    if (moneytype == MONEYTYPE_ACHIEVEMENTPTS && TraceWalletRole(m_pOwner))
        INF("wallet_trace op=set role=%u type=%d before=%lld requested=%d loading=%d",
            m_pOwner->GetObjID(), moneytype, static_cast<long long>(m_moneys[moneytype]), nCount,
            static_cast<int>(m_pOwner->IsLoading()));
    m_moneys[moneytype] = nCount;

#ifndef _ROBOT
    if (!m_pOwner->IsLoading())
    {
        CCliMessageHandler::GetInstance().DoSendMoneyChange(m_pOwner, moneytype, m_moneys[moneytype],
            m_moneys_daily_earned[moneytype], m_moneys_daily_used[moneytype], m_moneys_weekly_earned[moneytype], m_moneys_weekly_used[moneytype]);
    }
#endif // _ROBOT

    return errSuccess;
Exit0:
    return errUnknownError;
}

void CItemBag::AddGoldPool(INT32 money)
{
    m_gold_pool += money;
    if (m_gold_pool > 2000000000)
        m_gold_pool = 2000000000;

    DBG("%s goldpool: %d", m_pOwner->GetName(), m_gold_pool);

    if (g_GWConfig.DebugOption.dropstat)
    {
        DBG("%s goldpool: %d", m_pOwner->GetName(), m_gold_pool);
    }
}

void CItemBag::SubGoldPool(INT32 money)
{
    m_gold_pool -= money;
    if (m_gold_pool < -500000)
        m_gold_pool = -500000;

    if (g_GWConfig.DebugOption.dropstat)
    {
        DBG("%s goldpool: %d", m_pOwner->GetName(), m_gold_pool);
    }
}

INT32 CItemBag::GetGoldPool() const
{
    return m_gold_pool;
}

INT32 CItemBag::GetChanceByGoldPool() const
{
    if (m_gold_pool > -10000)
        return RATE_MAX;
    else if (m_gold_pool > -20000)
        return 8000;
    else if (m_gold_pool > -50000)
        return 6000;
    else if (m_gold_pool > -100000)
        return 4000;
    else
        return 2000;
}

INT32 CItemBag::BuySlots(UINT8 conslot, UINT8 slotcount)
{
#ifdef _ROBOT
    return errItemUnknown;
#else
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(conslot!=CONSLOT_DEFAULT&&conslot!=CONSLOT_BANK&&conslot!=CONSLOT_RESOURCE)return errItemInvalidPos;
    int require_money=0;
    const auto current = m_con_sizes[conslot];
    const auto initial = INIT_CONTAINER_SIZE[conslot];
    const auto maximum = MAX_CONTAINER_SIZE[conslot];
    const bool validCost = conslot == CONSLOT_BANK
        ? cqyh::client_services::WarehouseExpansionCost(current, slotcount, initial, maximum, g_GWConfig.nBankSlotCost, require_money)
        : cqyh::client_services::ExpansionCost(current, slotcount, initial, maximum,
            conslot == CONSLOT_DEFAULT ? g_GWConfig.nBagSlotCost : g_GWConfig.nResourceSlotCost, require_money);
    if (!validCost) return errItemInvalidPos;
    if(GetMoney(MONEYTYPE_02)<require_money)return errItemNotEnoughMoneytype02;
    if(require_money>0){int result=SubMoney(MONEYTYPE_02,require_money,MONEYLOG_BUY_SLOTS,0);if(result!=errSuccess)return result;}
    m_con_sizes[conslot]+=slotcount;
    CCliMessageHandler::GetInstance().DoSendContainerSizeChange(m_pOwner,conslot,m_con_sizes[conslot]);
    CCliMessageHandler::GetInstance().DoDLBuyConSlot(m_pOwner,conslot,m_con_sizes[conslot]);
    return errSuccess;
#endif
}

INT32 CItemBag::UpgradeSoul(UINT8 targetconslot, UINT8 targetitemslot, UINT8 srccount, UINT8 srcconslot[], UINT8 srcitemslot[])
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else

    INT32 nResult = errItemUnknown;
    Item* target_soul = GetItem(targetconslot, targetitemslot);
    const SOUL_DATA* target_soul_data = NULL;
    const SOUL_DATA* next_level_soul_data = NULL;
    Item* src_soul[MAX_SOUL_UPGRADE_SRC];
    const SOUL_DATA* src_soul_data[MAX_SOUL_UPGRADE_SRC];
    UINT8 src_soul_count[MAX_SOUL_UPGRADE_SRC];
    UINT8 real_src_count = 0;
    UINT32 total_price_value = 0;
    BOOL upgrade_success = FALSE;

    if (m_pOwner->GetVIPLevel() < vlLevel2)
    {
        CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
        PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

        nResult = m_pOwner->CanInteract(npc);
        PROCESS_ERROR(nResult == errSuccess);

        LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractSoul, errNpcNoSuchFunction);
    }

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(targetconslot, targetitemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(target_soul, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(srccount > 0 && srccount <= MAX_SOUL_UPGRADE_SRC, errItemUnknown);
    LOG_PROCESS_ERROR_RET_CODE(target_soul->m_pTemplate->m_byType == ITEMTYPE_SOUL, errItemCannotUpgradeSoul);

    target_soul_data = CDataManager<SOUL_DATA>::GetInstance().GetData(target_soul->m_iteminfo.m_nTemplateID);
    LOG_PROCESS_ERROR(target_soul_data);
    LOG_PROCESS_ERROR_RET_CODE(target_soul_data->m_nUpgradeSoulID > 0, errItemUpgradeSoulLimit);

    next_level_soul_data = CDataManager<SOUL_DATA>::GetInstance().GetData(target_soul_data->m_nUpgradeSoulID);
    LOG_PROCESS_ERROR(next_level_soul_data && next_level_soul_data->m_nPriceValue);

    //Normalize input; multiple materials may be stacked in the same slot
    memset(src_soul, 0, sizeof(src_soul));
    memset(src_soul_data, 0, sizeof(src_soul_data));
    memset(src_soul_count, 0, sizeof(src_soul_count));
    for (UINT8 i = 0; i < srccount; i++)
    {
        BOOL found_exist = FALSE;
        for (UINT8 j = 0; j < real_src_count; j++)
        {
            if (src_soul[j]->m_iteminfo.m_byConSlot == srcconslot[i] && src_soul[j]->m_iteminfo.m_byItemSlot == srcitemslot[i])
            {
                src_soul_count[j]++;
                found_exist = TRUE;
                break;
            }
        }
        if (!found_exist)
        {
            Item* _soul = GetItem(srcconslot[i], srcitemslot[i]);
            LOG_PROCESS_ERROR_RET_CODE(_soul, errItemNotFound);
            LOG_PROCESS_ERROR_RET_CODE(_soul->m_pTemplate->m_byType == ITEMTYPE_SOUL, errItemCannotUpgradeSoul);

            src_soul[real_src_count] = _soul;
            src_soul_data[real_src_count] = CDataManager<SOUL_DATA>::GetInstance().GetData(_soul->m_iteminfo.m_nTemplateID);
            LOG_PROCESS_ERROR(src_soul_data[real_src_count]);

            src_soul_count[real_src_count] = 1;
            real_src_count++;
        }
    }

    for (UINT8 i = 0; i < real_src_count; i++)
    {
        LOG_PROCESS_ERROR_RET_CODE(src_soul[i]->m_iteminfo.m_nCurDur >= src_soul_count[i], errItemNotEnough);
        total_price_value += src_soul_data[i]->m_nPriceValue * src_soul_count[i];
    }

    if (target_soul->m_iteminfo.m_nCurDur > 1)
    {
        LOG_PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);
    }

    //Remove materials
    for (UINT8 i = 0; i < real_src_count; i++)
    {
        INT32 ret = DeleteItemPos(src_soul[i]->m_iteminfo.m_byConSlot, src_soul[i]->m_iteminfo.m_byItemSlot, src_soul_count[i],
            ITEMLOG_UPGRADE_SOUL, 0);
        LOG_CHECK_ERROR(ret == errSuccess);
    }

    //Random
    upgrade_success = g_Random(next_level_soul_data->m_nPriceValue) < total_price_value;
    if (upgrade_success)
    {
        INT32 ret = DeleteItemPos(targetconslot, targetitemslot, 1, ITEMLOG_UPGRADE_SOUL, 0);
        LOG_CHECK_ERROR(ret == errSuccess);

        ret = AddItem(target_soul_data->m_nUpgradeSoulID, 1, ITEMLOG_UPGRADE_SOUL, 0, FALSE);
        LOG_CHECK_ERROR(ret == errSuccess);
    }

    CCliMessageHandler::GetInstance().DoSendUpgradeSoulResult(m_pOwner, upgrade_success);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

// Insert soul stone
INT32 CItemBag::AddSoul(UINT8 equipconslot, UINT8 equipitemslot, UINT8 socketindex, UINT8 soulconslot, UINT8 soulitemslot)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else

    INT32 nResult = errItemUnknown;
    Item* target_equip = GetItem(equipconslot, equipitemslot);
    Item* soul = GetItem(soulconslot, soulitemslot);
    const SOUL_DATA* soul_data = NULL;
    UINT8 target_socket_type = SOCKET_NONE;

    if (m_pOwner->GetVIPLevel() < vlLevel2)
    {
        CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
        PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

        nResult = m_pOwner->CanInteract(npc);
        PROCESS_ERROR(nResult == errSuccess);

        LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractSoul, errNpcNoSuchFunction);
    }

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(equipconslot, equipitemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(soulconslot, soulitemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(!_SrcDstSame(equipconslot, equipitemslot, soulconslot, soulitemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(target_equip, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(soul, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(equipconslot != CONSLOT_EQUIPPED && equipconslot != CONSLOT_HERO_EQUIPPED, errItemEquipped);
    LOG_PROCESS_ERROR(socketindex < MAX_SOCKET_COUNT);//At most 3 may be inserted
    LOG_PROCESS_ERROR_RET_CODE(soul->m_pTemplate->m_byType == ITEMTYPE_SOUL, errItemCannotAddSoul);//The inserted item must be a soul
    LOG_PROCESS_ERROR_RET_CODE(target_equip->m_pTemplate->m_byType == ITEMTYPE_EQUIP, errItemCannotAddSoul);//Can only be inserted into equipment

    target_socket_type = target_equip->m_iteminfo.GetSocketType(socketindex);
    LOG_PROCESS_ERROR(target_socket_type != SOCKET_NONE);//A socket is required
    LOG_PROCESS_ERROR_RET_CODE(target_equip->m_iteminfo.m_nSoulID[socketindex] == 0, errItemAlreadySocketed);

    soul_data = CDataManager<SOUL_DATA>::GetInstance().GetData(soul->m_iteminfo.m_nTemplateID);
    LOG_PROCESS_ERROR(soul_data);
    if (target_socket_type != SOCKET_COLORFUL || cqyh::weapon_craft::Find(target_equip->m_iteminfo.m_nTemplateID).tier)
    {
        //Colors must match unless the socket is multicolor
        LOG_PROCESS_ERROR_RET_CODE(target_socket_type == soul_data->m_nMatchSocket, errItemSocketNotMatch);
    }
    //LOG_PROCESS_ERROR(target_equip->m_pTemplate->m_byRequireLevel >= soul_data->m_nSoulLevel);//Soul level requirement must exceed the equipment level requirement

    //Insert once all conditions are met
    DeleteItemPos(soulconslot, soulitemslot, 1, ITEMLOG_INSERT_SOUL, 0);

    target_equip->m_iteminfo.m_nSoulID[socketindex] = soul_data->m_nTemplateID;
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, target_equip);

    if (target_equip->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_INSERT_SOUL,
            target_equip->m_iteminfo);
    }

    CCliMessageHandler::GetInstance().DoSendAddSoulResult(m_pOwner, errSuccess);

    CAdventure::GetInstance().OnAddSoul(m_pOwner);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

// Remove soul stone
INT32 CItemBag::RemoveSoul(UINT8 conslot, UINT8 itemslot, UINT8 socketindex)
{
#ifdef _ROBOT
    //TODO
    return errItemUnknown;
#else

    INT32 nResult = errItemUnknown;
    Item* target_equip = GetItem(conslot, itemslot);
    const SOUL_DATA* soul_data = NULL;

    if (m_pOwner->GetVIPLevel() < vlLevel2)
    {
        CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
        PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

        nResult = m_pOwner->CanInteract(npc);
        PROCESS_ERROR(nResult == errSuccess);

        LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractSoul, errNpcNoSuchFunction);
    }

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(target_equip, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(conslot != CONSLOT_EQUIPPED && conslot != CONSLOT_HERO_EQUIPPED, errItemEquipped);
    LOG_PROCESS_ERROR(socketindex < MAX_SOCKET_COUNT);
    LOG_PROCESS_ERROR_RET_CODE(target_equip->m_pTemplate->m_byType == ITEMTYPE_EQUIP, errItemCannotAddSoul);
    LOG_PROCESS_ERROR_RET_CODE((target_equip->m_iteminfo.m_dwSocketCombination & cqyh::holy_stone::Colors) > 0, errItemCannotAddSoul);
    LOG_PROCESS_ERROR(target_equip->m_iteminfo.GetSocketType(socketindex) != SOCKET_NONE);
    LOG_PROCESS_ERROR_RET_CODE(target_equip->m_iteminfo.m_nSoulID[socketindex] != 0, errItemNotSocketed);

    soul_data = CDataManager<SOUL_DATA>::GetInstance().GetData(target_equip->m_iteminfo.m_nSoulID[socketindex]);
    LOG_PROCESS_ERROR(soul_data);
    LOG_PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= soul_data->m_nRemovePrice, errItemNotEnoughMoneytype02);
    LOG_PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);

    SubMoney(MONEYTYPE_02, soul_data->m_nRemovePrice, MONEYLOG_REMOVE_SOUL, 0);
    AddItem(target_equip->m_iteminfo.m_nSoulID[socketindex], 1, ITEMLOG_REMOVE_SOUL, 0, FALSE);

    target_equip->m_iteminfo.m_nSoulID[socketindex] = 0;
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, target_equip);

    if (target_equip->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_REMOVE_SOUL,
            target_equip->m_iteminfo);
    }

    CCliMessageHandler::GetInstance().DoSendRemoveSoulResult(m_pOwner, errSuccess);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

// Normal inscription refinement
INT32 CItemBag::RuneItem(UINT8 conslot, UINT8 itemslot, INT32 itemid)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else

    BOOL bRet = FALSE;
    INT32 nResult = errItemUnknown;
    INT32 nRuneID = 0;
    const RUNE_DATA* pcRuneData = NULL;
    Item* weapon = GetItem(conslot, itemslot);
    INT32 runegroup = 1;
    INT32 nRuneRootCount = 0;
    const INT32 stoneClass = WsRuneMaterialPolicy::StoneClass(itemid);
    UINT32 previousProgress = 0;
    const bool boundStone = WsRuneMaterialPolicy::IsBoundStone(itemid);
    const bool tracksRoot = stoneClass >= 0;
    CNpc* completePoolNpc = nullptr;
    const INT32 silverCost = WsRuneMaterialPolicy::RefinementSilverCost(itemid, RUNE_ITEM_COST);

    if (m_pOwner->GetVIPLevel() < vlLevel2)
    {
        CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
        PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

        nResult = m_pOwner->CanInteract(npc);
        PROCESS_ERROR(nResult == errSuccess);

        LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractRune, errNpcNoSuchFunction);

        runegroup = npc->GetNpcData()->nRuneGroup;
    }

    // VIP portable refinement keeps its old pool unless the role is really
    // interacting with one of the requested complete-pool NPCs.
    completePoolNpc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    if(completePoolNpc&&completePoolNpc->GetNpcData()&&completePoolNpc->GetNpcData()->bInteractRune&&
       WsRuneScope::IsCompleteNpc(completePoolNpc->GetNpcData()->nTemplateID)&&
       m_pOwner->CanInteract(completePoolNpc)==errSuccess)
        runegroup=WsRuneScope::CompletePoolGroup;

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(weapon, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(weapon->m_pTemplate->m_byType == ITEMTYPE_EQUIP, errItemRuneError);
    LOG_PROCESS_ERROR_RET_CODE(weapon->m_pTemplate->m_bySubType == ITEMSUBTYPE_EQUIP_WEAPON, errItemRuneError);
    LOG_PROCESS_ERROR_RET_CODE(stoneClass >= 0, errItemTypeMismatch);
    LOG_PROCESS_ERROR_RET_CODE(!boundStone || m_pOwner->GetClass() == stoneClass, errItemUnsatisfied);
    LOG_PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= silverCost, errItemNotEnoughMoneytype02);
    LOG_PROCESS_ERROR_RET_CODE(GetItemCount(itemid) >= 1, errItemRuneNotEnoughMaterial);
    // Refinement has no character-level requirement.
    if (m_pOwner->GetScene()->GetSceneID() == m_pOwner->GetGuildID())
    {
        LOG_PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_GUILD) >= GUILD_RUNE_COST, errGuildNotEnoughContribution);
    }

    if (tracksRoot)
        nRuneRootCount = m_pOwner->GetRuneRootCount(rrrNormal, stoneClass);

    previousProgress=weapon->m_iteminfo.m_dwCostMoney;
    if (WsRuneMaterialPolicy::CountsTowardsSecondSlot(itemid))
        weapon->m_iteminfo.m_dwCostMoney=static_cast<UINT32>(std::min<UINT64>(0xffffffffu,static_cast<UINT64>(previousProgress)+RUNE_ITEM_COST));
    if (conslot == CONSLOT_EQUIPPED && itemslot == NES_MAIN_HAND && weapon->m_iteminfo.m_nCurDur > 0)
        weapon->OnUnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);

    if (tracksRoot && nRuneRootCount + 1 >= RUNE_ROOT_NORMAL)
    {
        const auto* equip=static_cast<const EQUIP_DATA*>(weapon->m_pTemplate);
        const int slot=weapon->m_iteminfo.m_wRune[0] && equip->m_dwSecondRuneCostMax>0 && weapon->m_iteminfo.m_dwCostMoney>=equip->m_dwSecondRuneCostMax?1:0;
        const auto* other=CDataManager<RUNE_DATA>::GetInstance().GetData(weapon->m_iteminfo.m_wRune[1-slot]);
        int preferred=stoneClass==clsWarrior?RUNE_ROOT_NORMAL_Warrior:stoneClass==clsMage?RUNE_ROOT_NORMAL_Mage:stoneClass==clsTaoist?RUNE_ROOT_NORMAL_Taoist:0;
        const RUNE_DATA* best=nullptr;
        auto& manager=CDataManager<RUNE_DATA>::GetInstance();
        for(const auto* data=manager.GetFirstData();data;data=manager.GetNextData()){
            if(data->nClass!=stoneClass||data->nGroup>runegroup||(other&&data->nSpellID==other->nSpellID))continue;
            if(WsRuneScope::IsCompleteGroup(runegroup)&&!WsRuneScope::IsLegal(data->nRuneID,data->nClass,data->nSpellID,data->nRuneSlot))continue;
            if(data->nRuneID==preferred){best=data;break;}
            if(!best||data->nRarity>best->nRarity||(data->nRarity==best->nRarity&&data->nPriority>best->nPriority))best=data;
        }
        if(best){nRuneID=best->nRuneID;weapon->m_iteminfo.m_wRune[slot]=nRuneID;}

    }
    else
        nRuneID = CItemMgr::GetInstance().GenerateRandomRuneData(
            m_pOwner->GetServerGroup(), weapon, stoneClass, m_pOwner->GetLevel(), runegroup);

    // Selection failure restores equipped effects and leaves money, materials,
    // progression and success acknowledgement untouched.
    if (conslot == CONSLOT_EQUIPPED && itemslot == NES_MAIN_HAND && weapon->m_iteminfo.m_nCurDur > 0)
        weapon->OnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);
    if(nRuneID<=0)weapon->m_iteminfo.m_dwCostMoney=previousProgress;
    LOG_PROCESS_ERROR_RET_CODE(nRuneID > 0, errItemCannotUse);
    if (tracksRoot)
        m_pOwner->IncRuneRootCount(rrrNormal, stoneClass);
    WsClearRunePending();

    // Delete item
    DeleteItemId(itemid, 1, ITEMLOG_RUNE, FALSE, 0);

    // Deduct money
    if (silverCost > 0)
        SubMoney(MONEYTYPE_02, silverCost, MONEYLOG_RUNE, 0);


    // Check whether the current scene is a guild map
    if (m_pOwner->GetScene()->GetSceneID() == m_pOwner->GetGuildID())
    {
        SubMoney(MONEYTYPE_GUILD, GUILD_RUNE_COST, MONEYLOG_INVALID, 0);
    }

    // Get the inscription template by ID
    pcRuneData = CDataManager<RUNE_DATA>::GetInstance().GetData(nRuneID);
    if (pcRuneData)
    {
        // Send announcement
        if (pcRuneData->nBroadCast)
        {
            char szBroadcast[1024];
            const char* pcszFormat = CGameWorld::GetInstance().GetString(essItemRuneSuccess);
            LOG_CHECK_ERROR(pcszFormat);

            if (pcszFormat)
            {
                snprintf(szBroadcast, 1024, "<#P0:<#PN:%s>><#R:%d><#T:%s>", m_pOwner->GetName(), nRuneID, pcszFormat);
            }
            else
            {
                strxcpy(szBroadcast, "cannot found essItemRuneSuccess", sizeof(szBroadcast));
            }
            m_pOwner->Say(cctGroup, cltTvShow, szBroadcast);
        }

        // Synchronize Baixiaosheng
        if (pcRuneData->nHandbookType != 0)
            m_pOwner->GetAchievementList().ActivateHandbook(pcRuneData->nHandbookType, pcRuneData->nHandbookIndex);
    }

    CCliMessageHandler::GetInstance().DoWsRuneNodes(m_pOwner);

    // Send packet to synchronize equipment data
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, weapon);

    // Log equipment refinement
    if (weapon->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_RUNE,
            weapon->m_iteminfo);
    }

    // Send packet to synchronize refinement
    cqyh::achievement::RecordCount(m_pOwner, cqyh::achievement::WeaponRuneRefinements);
    CCliMessageHandler::GetInstance().DoSendRuneItem(m_pOwner, errSuccess);

    // Log inscription item change
    CCliMessageHandler::GetInstance().DoDLRuneItem(
        m_pOwner->GetObjID(),
        m_pOwner->GetServerGroup(),
        m_pOwner->GetLevel(),
        weapon->m_pTemplate->m_nTemplateID,
        itemid,
        nRuneID);

    // Notify the player of node information
    m_pOwner->NotifyRole_RuneRootCount(rrrNormal, stoneClass);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

// Advanced inscription refinement
INT32 CItemBag::RuneItemAdvance(UINT8 conslot, UINT8 itemslot, INT32 itemid)
{
#ifdef _ROBOT
    return errItemUnknown;
#else

    BOOL bRet = FALSE;
    INT32 nResult = errItemUnknown;
    INT32 nRuneID = 0;
    const RUNE_DATA* pcRuneData = NULL;
    Item* weapon = GetItem(conslot, itemslot);
    INT32 runegroup = 1;
    INT32 nRuneRootCount = 0;

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(weapon, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(weapon->m_pTemplate->m_byType == ITEMTYPE_EQUIP, errItemRuneError);
    LOG_PROCESS_ERROR_RET_CODE(weapon->m_pTemplate->m_bySubType == ITEMSUBTYPE_EQUIP_WEAPON, errItemRuneError);
    LOG_PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= RUNE_ITEM_COST_HIGH, errItemNotEnoughMoneytype02);  // Advanced refinement costs 100,000 gold
    LOG_PROCESS_ERROR_RET_CODE(GetItemCount(itemid) >= 1, errItemRuneNotEnoughMaterial);
    if (m_pOwner->GetScene()->GetSceneID() == m_pOwner->GetGuildID())
    {
        LOG_PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_GUILD) >= GUILD_RUNE_COST, errGuildNotEnoughContribution);
    }

    // With two slots, a zero in slot 2 means no inscription is present and refinement is unavailable
    if (weapon->m_iteminfo.m_wRune[1] == 0)
        return nResult;

    // Get node value
    if (itemid == RUNE_ITEMID_WARRIOR_1)
        nRuneRootCount = m_pOwner->GetRuneRootCount(rrrAdvanced, clsWarrior);
    else if (itemid == RUNE_ITEMID_MAGE_1)
        nRuneRootCount = m_pOwner->GetRuneRootCount(rrrAdvanced, clsMage);
    else if (itemid == RUNE_ITEMID_TAOIST_1)
        nRuneRootCount = m_pOwner->GetRuneRootCount(rrrAdvanced, clsTaoist);

    // Node reaches 500
    if (nRuneRootCount >= RUNE_ROOT_ADVANCED)
    {
        if (conslot == CONSLOT_EQUIPPED && itemslot == NES_MAIN_HAND && weapon->m_iteminfo.m_nCurDur > 0)
            weapon->OnUnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);

        if (itemid == RUNE_ITEMID_WARRIOR_1)
        {
            nRuneID = RUNE_ROOT_ADVANCED_Warrior;  // Divine Body inscription
            m_pOwner->IncRuneRootCount(rrrAdvanced, clsWarrior);
        }
        else if (itemid == RUNE_ITEMID_MAGE_1)
        {
            nRuneID = RUNE_ROOT_ADVANCED_Mage;  // Fire Rain inscription
            m_pOwner->IncRuneRootCount(rrrAdvanced, clsMage);
        }
        else if (itemid == RUNE_ITEMID_TAOIST_1)
        {
            nRuneID = RUNE_ROOT_ADVANCED_Taoist;  // Soul Reaping inscription
            m_pOwner->IncRuneRootCount(rrrAdvanced, clsTaoist);
        }
        else
        {
            LOG_PROCESS_ERROR(FALSE);
        }

        // Use slot 2
        weapon->m_iteminfo.m_wRune[1] = nRuneID;

        if (conslot == CONSLOT_EQUIPPED && itemslot == NES_MAIN_HAND && weapon->m_iteminfo.m_nCurDur > 0)
            weapon->OnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);
    }
    // Node threshold not reached
    else
    {
        if (itemid == RUNE_ITEMID_WARRIOR_1 || itemid == RUNE_ITEMID_MAGE_1 || itemid == RUNE_ITEMID_TAOIST_1)
        {
            if (itemid == RUNE_ITEMID_WARRIOR_1)
            {
                nRuneID = CItemMgr::GetInstance().GenerateRandomRuneDataAdvanced(m_pOwner->GetServerGroup(), weapon, clsWarrior, m_pOwner->GetLevel(), runegroup);
                m_pOwner->IncRuneRootCount(rrrAdvanced, clsWarrior);
            }
            else if (itemid == RUNE_ITEMID_MAGE_1)
            {
                nRuneID = CItemMgr::GetInstance().GenerateRandomRuneDataAdvanced(m_pOwner->GetServerGroup(), weapon, clsMage, m_pOwner->GetLevel(), runegroup);
                m_pOwner->IncRuneRootCount(rrrAdvanced, clsMage);
            }
            else if (itemid == RUNE_ITEMID_TAOIST_1)
            {
                nRuneID = CItemMgr::GetInstance().GenerateRandomRuneDataAdvanced(m_pOwner->GetServerGroup(), weapon, clsTaoist, m_pOwner->GetLevel(), runegroup);
                m_pOwner->IncRuneRootCount(rrrAdvanced, clsTaoist);
            }
        }
        else
        {
            LOG_PROCESS_ERROR(FALSE);
        }
    }

    // Delete item
    DeleteItemId(itemid, 1, ITEMLOG_RUNE, FALSE, 0);

    // Deduct money
    SubMoney(MONEYTYPE_02, RUNE_ITEM_COST_HIGH, MONEYLOG_RUNE, 0);
    weapon->m_iteminfo.m_dwCostMoney += RUNE_ITEM_COST_HIGH;

    // Check whether the current scene is a guild map
    if (m_pOwner->GetScene()->GetSceneID() == m_pOwner->GetGuildID())
    {
        SubMoney(MONEYTYPE_GUILD, GUILD_RUNE_COST, MONEYLOG_INVALID, 0);
    }

    // Save advanced refinement result in a temporary field
    m_pOwner->SetRuneItemHighResult(nRuneID);

    // Send packet to synchronize advanced refinement result
    if (nRuneID > 0)
        cqyh::achievement::RecordCount(m_pOwner, cqyh::achievement::WeaponRuneRefinements);
    CCliMessageHandler::GetInstance().DoSendRuneItemAdvance(m_pOwner, errSuccess, weapon->m_iteminfo.m_wRune[0], nRuneID);

    // Write log
    if (weapon->m_pTemplate->m_byLog)
    {
        // Inscription item changed
        CCliMessageHandler::GetInstance().DoDLRuneItem(
            m_pOwner->GetObjID(),
            m_pOwner->GetServerGroup(),
            m_pOwner->GetLevel(),
            weapon->m_pTemplate->m_nTemplateID,
            itemid,
            nRuneID);
    }

    // Notify the player of node information
    {
        if (itemid == RUNE_ITEMID_WARRIOR_1)
        {
            m_pOwner->NotifyRole_RuneRootCount(rrrAdvanced, clsWarrior);
        }
        else if (itemid == RUNE_ITEMID_MAGE_1)
        {
            m_pOwner->NotifyRole_RuneRootCount(rrrAdvanced, clsMage);
        }
        else if (itemid == RUNE_ITEMID_TAOIST_1)
        {
            m_pOwner->NotifyRole_RuneRootCount(rrrAdvanced, clsTaoist);
        }
    }

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

// Confirm advanced refinement
INT32 CItemBag::RuneItemConfirm(UINT8 conslot, UINT8 itemslot)
{
    INT32 nResult = errItemUnknown;
    const EQUIP_DATA* equip_data = NULL;
    Item* weapon = GetItem(conslot, itemslot);

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(weapon, errItemNotFound);
    LOG_PROCESS_ERROR_RET_CODE(weapon->m_pTemplate->m_byType == ITEMTYPE_EQUIP, errItemRuneError);
    LOG_PROCESS_ERROR_RET_CODE(weapon->m_pTemplate->m_bySubType == ITEMSUBTYPE_EQUIP_WEAPON, errItemRuneError);

    equip_data = (const EQUIP_DATA*)weapon->m_pTemplate;

    // Unequip item
    if (conslot == CONSLOT_EQUIPPED && itemslot == NES_MAIN_HAND && weapon->m_iteminfo.m_nCurDur > 0)
        weapon->OnUnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);

    // Replace inscription attributes in slot 2
    if (weapon->m_iteminfo.m_wRune[1] || (weapon->m_iteminfo.m_dwCostMoney >= equip_data->m_dwSecondRuneCostMax))
    {
        weapon->m_iteminfo.m_wRune[1] = m_pOwner->GetRuneItemHighResult();
    }

    // Equip item
    if (conslot == CONSLOT_EQUIPPED && itemslot == NES_MAIN_HAND && weapon->m_iteminfo.m_nCurDur > 0)
        weapon->OnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);

    // Send packet to synchronize equipment data
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, weapon);

    // Send packet to synchronize refinement confirmation
    CCliMessageHandler::GetInstance().DoSendRuneItemConfirm(m_pOwner, errSuccess);

    // Write log
    if (weapon->m_pTemplate->m_byLog)
    {
        // Equipment data changed
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_RUNE,
            weapon->m_iteminfo);
    }

    return errSuccess;

Exit0:
    return nResult;
}

// Privileged GM command only. Unregister the original IDs before writing
// either replacement. Normal crafting costs and preset switching stay separate.
bool CItemBag::GmWeaponRunes(int first,int second)
{
    if(!m_pOwner || m_pOwner->IsDead() || m_pOwner->IsLoading() ||
       m_pOwner->GetMoveState()==CMS_STALL || m_pOwner->GetTrade()->IsTrading())return false;
    Item* weapon=GetItem(CONSLOT_EQUIPPED,NES_MAIN_HAND);
    if(!weapon || !weapon->m_bAttrEffective || weapon->m_iteminfo.m_nCurDur<=0 ||
       weapon->m_pTemplate->m_byType!=ITEMTYPE_EQUIP ||
       weapon->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_WEAPON)return false;
    const int cls=m_pOwner->GetClass();
    int previous=0;
    for(int id:{first,second}){
        if(!id)continue;
        if(id<0 || id>65535)return false;
        const auto* rune=CDataManager<RUNE_DATA>::GetInstance().GetData(id);
        if(!rune || previous==rune->nSpellID ||
           !WsRuneScope::IsLegal(id,cls,rune->nSpellID,rune->nRuneSlot) ||
           !CSpellConfig::GetInstance().FindSpellTemplate(rune->nSpellID,0,rune->nRuneSlot))return false;
        previous=rune->nSpellID;
    }
    auto& ids=weapon->m_iteminfo.m_wRune;
    if(ids[0]==first && ids[1]==second)return true;
    const auto refine=EquipmentRefineLevel(NES_MAIN_HAND);
    weapon->OnUnEquip(m_pOwner,refine,cls,NES_MAIN_HAND);
    ids[0]=static_cast<UINT16>(first);
    ids[1]=static_cast<UINT16>(second);
    weapon->OnEquip(m_pOwner,refine,cls,NES_MAIN_HAND);
    WsClearRunePending();
    auto& handler=CCliMessageHandler::GetInstance();
    handler.DoSendItemChange(m_pOwner,weapon);
    handler.DoSyncSpellBook(m_pOwner);
    handler.DoSaveRole(m_pOwner,FALSE);
    return true;
}

// Test inscription - parameter: inscription ID (e.g. 10314)
INT32 CItemBag::RuneTest(INT32 nRuneID)
{
    INT32 nResult = errItemUnknown;

    // Use the currently equipped weapon by default
    Item* weapon = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    LOG_PROCESS_ERROR_RET_CODE(weapon, errItemNotFound);

    // Remove current equipment attributes
    weapon->OnUnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);

    // Assign inscription
    weapon->m_iteminfo.m_wRune[0] = nRuneID;

    // Add current equipment attributes
    weapon->OnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);

    // Send packet to synchronize equipment data
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, weapon);

    // Send packet to synchronize refinement
    CCliMessageHandler::GetInstance().DoSendRuneItem(m_pOwner, errSuccess);

Exit0:
    return nResult;
}

// Create socket
INT32 CItemBag::EquipAddSocket(INT32 nIndex)
{
    INT32 nItemID = 91115;  // 91115 - socket stone
    Item* pEquip = NULL;
    INT32 nEquipSlot = -1;
    const EQUIP_DATA* equip_data = NULL;

    if (m_pOwner->IsDead() == TRUE)
        return errItemRoleDead;  // Character is dead

    if (m_pOwner->GetMoveState() == CMS_STALL)
        return errItemStall;  // Currently operating a stall

    if (m_pOwner->GetTrade()->IsTrading())
        return errItemTrading;  // Currently trading

    // 11 helmet, 12 armor, 13 belt, 14 shoes, 15 shoulders, 16 bracers, 17 cloak
    switch (nIndex)
    {
    case 11: nEquipSlot = NES_HEAD;     break;
    case 12: nEquipSlot = NES_BODY;     break;
    case 13: nEquipSlot = NES_WAIST;    break;
    case 14: nEquipSlot = NES_FOOT;     break;
    case 15: nEquipSlot = NES_SHOULDER; break;
    case 16: nEquipSlot = NES_ARM;      break;
    case 17: nEquipSlot = NES_BACK;     break;
    }

    pEquip = GetItem(CONSLOT_EQUIPPED, nEquipSlot);
    if (pEquip == NULL)
        return asetEquipIsNull;  // Equipment does not exist

    equip_data = (const EQUIP_DATA*)pEquip->m_pTemplate;
    if (equip_data->m_byCanSocket != 1)
        return asetEquipCantSocket;  // Equipment cannot receive sockets

    // Get current equipment socket count
    INT32 nSocketCount = 0;
    UINT8 bySocket_0 = (pEquip->m_iteminfo.m_dwSocketCombination >> 0) & 0xFF;
    UINT8 bySocket_1 = (pEquip->m_iteminfo.m_dwSocketCombination >> 8) & 0xFF;
    if (bySocket_0 != 0)
        nSocketCount += 1;
    if (bySocket_1 != 0)
        nSocketCount += 1;

    // Check maximum equipment socket count
    if (nSocketCount >= equip_data->m_bySocketCountMaxNew)
        return asetEquipCantNotBeAddSocket;  // Equipment cannot receive another socket

    // Determine which socket to create
    INT32 nSocketSlot = 0;
    if (bySocket_0 == 0 && bySocket_1 == 0)
        nSocketSlot = 0;
    if (bySocket_0 != 0 && bySocket_1 == 0)
        nSocketSlot = 1;
    if (nSocketSlot != 0 && nSocketSlot != 1)
        return asetEquipAddSocketSlotUnknown;  // Unknown socket position error

    // Find required material count
    INT32 nNeedItemCount = 0;
    if (nSocketSlot == 0)
        nNeedItemCount = equip_data->m_byFirstSocketCost;
    if (nSocketSlot == 1)
        nNeedItemCount = equip_data->m_bySecondSocketCost;
    if (nNeedItemCount == 0)
        return asetEquipNeedItemCount;  // Failed to obtain socket material cost

    // Get current material count in bag
    INT32 nNowItemCount = GetItemCount(nItemID);
    if (nNowItemCount < nNeedItemCount)
        return asetEquipItemNotEnough;  // Insufficient socket materials

    // Delete item and consume materials
    DeleteItemId(nItemID, nNeedItemCount, ITEMLOG_EQUIP_ADD_SOCKET, FALSE, 0);

    // Set socket color; new sockets default to yellow
    pEquip->m_iteminfo.m_dwSocketCombination |= SOCKET_YELLOW << (nSocketSlot * 8);

    // Send packet to synchronize equipment data
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, pEquip);

    // Log equipment refinement
    if (pEquip->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_EQUIP_ADD_SOCKET,
            pEquip->m_iteminfo);

        // Log socket changes (later add a log function modeled on these parameters)
        //CCliMessageHandler::GetInstance().DoDLRuneItem(
        //    m_pOwner->GetObjID(),
        //    m_pOwner->GetServerGroup(),
        //    m_pOwner->GetLevel(),
        //    pEquip->m_pTemplate->m_nTemplateID,
        //    itemid,
        //    nRuneID);
    }

    return errSuccess;
}

// Engrave color
INT32 CItemBag::SetSocketColor(INT32 nIndex, INT32 nTargetColor)
{
    INT32 nItemID = 91116;  // 91116 - color engraving stone
    Item* pEquip = NULL;
    INT32 nEquipSlot = -1;
    const EQUIP_DATA* equip_data = NULL;

    INT32 nCheckSlotColor = SOCKET_NONE;  // Check the other socket
    INT32 nTargetSlot = -1;  // Target socket index

    if (nTargetColor < SOCKET_RED || nTargetColor > SOCKET_PURPLE)
        return ssctEquipSetColorError;  // Invalid engraving color

    if (m_pOwner->IsDead() == TRUE)
        return errItemRoleDead;  // Character is dead

    if (m_pOwner->GetMoveState() == CMS_STALL)
        return errItemStall;  // Currently operating a stall

    if (m_pOwner->GetTrade()->IsTrading())
        return errItemTrading;  // Currently trading

    // Socket 1: 21 helmet, 22 armor, 23 belt, 24 shoes, 25 shoulders, 26 bracers, 27 cloak
    // Socket 2: 31 helmet, 32 armor, 33 belt, 34 shoes, 35 shoulders, 36 bracers, 37 cloak
    switch (nIndex)
    {
    case 21:
    case 31:
        nEquipSlot = NES_HEAD;
        break;
    case 22:
    case 32:
        nEquipSlot = NES_BODY;
        break;
    case 23:
    case 33:
        nEquipSlot = NES_WAIST;
        break;
    case 24:
    case 34:
        nEquipSlot = NES_FOOT;
        break;
    case 25:
    case 35:
        nEquipSlot = NES_SHOULDER;
        break;
    case 26:
    case 36:
        nEquipSlot = NES_ARM;
        break;
    case 27:
    case 37:
        nEquipSlot = NES_BACK;
        break;
    }

    pEquip = GetItem(CONSLOT_EQUIPPED, nEquipSlot);
    if (pEquip == NULL)
        return ssctEquipIsNull;  // Equipment does not exist

    equip_data = (const EQUIP_DATA*)pEquip->m_pTemplate;
    if (equip_data->m_byCanSocket != 1)
        return ssctEquipCantSetColor;  // Equipment cannot be color-engraved

    UINT8 bySocketColor_0 = (pEquip->m_iteminfo.m_dwSocketCombination >> 0) & 0xFF;
    UINT8 bySocketColor_1 = (pEquip->m_iteminfo.m_dwSocketCombination >> 8) & 0xFF;

    // Get required material count
    INT32 nNeedItemCount = 0;

    // Engrave socket 1
    if (nIndex >= 21 && nIndex <= 27)
    {
        if (bySocketColor_0 == SOCKET_NONE)
            return ssctEquipNoSocket1;  // Target socket 1 does not exist

        // Check socket 2
        if (bySocketColor_1 == SOCKET_NONE)
            nCheckSlotColor = SOCKET_YELLOW;    // Treat as yellow
        else
            nCheckSlotColor = bySocketColor_1;  // Socket 2 exists

        nTargetSlot = 0;

        nNeedItemCount = GetSetSocketColorCost(nTargetColor, nCheckSlotColor);
    }
    // Engrave socket 2
    else if (nIndex >= 31 && nIndex <= 37)
    {
        if (bySocketColor_0 == SOCKET_NONE)
            return ssctEquipNoSocket1;  // Target socket 1 does not exist

        if (bySocketColor_1 == SOCKET_NONE)
            return ssctEquipNoSocket2;  // Target socket 2 does not exist

        nCheckSlotColor = bySocketColor_0;   // Check socket 1 color

        nTargetSlot = 1;

        nNeedItemCount = GetSetSocketColorCost(nTargetColor, nCheckSlotColor);
    }

    if (nNeedItemCount == 0)
        return ssctEquipNeedItemCount;  // Failed to obtain socket material cost
    if (nTargetSlot == -1)
        return ssctEquipSetSlotError;  // Invalid target socket

    // Get current material count in bag
    INT32 nNowItemCount = GetItemCount(nItemID);
    if (nNowItemCount < nNeedItemCount)
        return ssctEquipItemNotEnough;  // Insufficient engraving materials

    WRN("Slot now 0-[%d], 1-[%d], nColor %d, nTargetSlot %d, nNeedItemCount %d",
        bySocketColor_0, bySocketColor_1, nTargetColor, nTargetSlot, nNeedItemCount);

    // Delete item and consume materials
    DeleteItemId(nItemID, nNeedItemCount, ITEMLOG_EQUIP_SET_COLOR, FALSE, 0);

    // Change socket color: clear the old value before writing; blindly using |= would combine values
    pEquip->m_iteminfo.m_dwSocketCombination &= ~(0xFF << (nTargetSlot * 8));  // First clear the old value
    pEquip->m_iteminfo.m_dwSocketCombination |= nTargetColor << (nTargetSlot * 8);   // Then write the new value

    // Send packet to synchronize equipment data
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, pEquip);

    // Log equipment refinement
    if (pEquip->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_EQUIP_SET_COLOR,
            pEquip->m_iteminfo);

        // Log item color changes (later add a log function modeled on these parameters)
        //CCliMessageHandler::GetInstance().DoDLRuneItem(
        //    m_pOwner->GetObjID(),
        //    m_pOwner->GetServerGroup(),
        //    m_pOwner->GetLevel(),
        //    pEquip->m_pTemplate->m_nTemplateID,
        //    itemid,
        //    nRuneID);
    }

    return errSuccess;
}

INT32 CItemBag::GetSetSocketColorCost(int targetID, int CheckID)
{
    const static std::vector<std::vector<int>> vecSetSocketColor =
    {
        // Column 0 is the ID and is excluded; columns 1-5 correspond to red 1 / yellow 2 / blue 3 / green 3 / purple 5
        // Change data so red, green, and blue have the same cost
        { 1, 235, 50, 70,  135, 55 },     // ID=1, SOCKET_RED
        { 2, 10,  10, 10,  10,  10 },     // ID=2, SOCKET_YELLOW
        { 3, 60,  50, 235,  85,  45 },    // ID=3, SOCKET_BLUE
        { 4, 160, 50, 120, 235, 75 },     // ID=4, SOCKET_GREEN
        { 5, 40,  10, 40,  35,  35 },     // ID=5, SOCKET_PURPLE

        // Original data
        //{ 1, 110, 25, 70,  135, 55 },    // ID=1, SOCKET_RED
        //{ 2, 10,  10, 10,  10,  10 },    // ID=2, SOCKET_YELLOW
        //{ 3, 60,  15, 70,  85,  45 },    // ID=3, SOCKET_BLUE
        //{ 4, 160, 50, 120, 235, 75 },    // ID=4, SOCKET_GREEN
        //{ 5, 40,  10, 40,  35,  35 },    // ID=5, SOCKET_PURPLE
    };

    // Find the row by target color ID and the column by current color; their intersection is the cost
    // Original example
    // Suppose both sockets are yellow and one should become blue
    // With two yellow sockets, target blue is row 3 and current yellow is column 2; the cost is 15
    // With yellow and blue sockets, changing yellow to green uses row 4 and column 2; the cost is 50
    // With green and blue sockets, changing blue to red uses row 1 and column 3; the cost is 70
    for (const auto& row : vecSetSocketColor)
    {
        if (row[0] == targetID) // The first element of each row is the ID
        {
            if (CheckID >= 1 && CheckID < row.size())
            {
                return row[CheckID];  // Return the value in the corresponding column
            }
            break;
        }
    }
    return 0;  // Not found
}

// Obtain destiny weapon
Item* CItemBag::GetWargear()
{
    Item* item=GetItem(CONSLOT_RECOVER,0);
    if(!item||!item->m_pTemplate||item->m_iteminfo.m_nCurDur<=0||!_Satisfied(m_pOwner,item))return nullptr;
    const int id=item->m_pTemplate->m_nTemplateID;
    if(!cqyh::wargear::ClassAllowed(id,m_pOwner->GetClass()))return nullptr;
    return item;
}
void CItemBag::ConsumeWargearDur(INT32 amount)
{
    Item* item=GetWargear();if(!item||amount<=0)return;
    const int exhaustedID=item->m_pTemplate->m_nTemplateID;
    item->m_iteminfo.m_nCurDur=(std::max)(0,item->m_iteminfo.m_nCurDur-amount);
    if(item->m_iteminfo.m_nCurDur>0){
#ifndef _ROBOT
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,item);
#endif
        return;
    }
    // Called only on a positive -> zero transition. Zero-energy, nonrepairable
    // battle tools expire just like the recovery stones in this same slot.
    if(item->m_pTemplate->m_byType==ITEMTYPE_EQUIP)item->OnUnEquip(m_pOwner,0,m_pOwner->GetClass(),NES_WARGEAR);
    if(DeleteItemPos(CONSLOT_RECOVER,0,1,ITEMLOG_RECOVER_USED_UP,0)!=errSuccess)return;
    bool replaced=false;
    for(int priority=0;priority<2&&!replaced;++priority)for(int con:{CONSLOT_DEFAULT,CONSLOT_RESOURCE}){
        for(const auto& entry:m_cons[con]){
            Item* next=entry.second;if(!next||!next->m_pTemplate||next->m_iteminfo.m_nCurDur<=0)continue;
            const int id=next->m_pTemplate->m_nTemplateID;
            if(priority==0?id!=exhaustedID:(id!=421&&id!=99999118))continue;
            if(!cqyh::wargear::ClassAllowed(id,m_pOwner->GetClass())||!_Satisfied(m_pOwner,next))continue;
            const int result=MoveItem(static_cast<UINT8>(con),entry.first,CONSLOT_RECOVER,0);
            if(result==errSuccess)replaced=true;
            // MoveItem may erase this iterator; never use it after admission.
            if(replaced)break;
        }
        if(replaced)break;
    }
#ifndef _ROBOT
    CCliMessageHandler::GetInstance().DoSyncRoleEquipData(m_pOwner,m_pOwner,0);
#endif
}

BOOL CItemBag::CanReplaceSpellItem(INT32 id,INT32 type,INT32 subtype,INT32 count)
{
    Item* item=GetWargear();if(!item||count<=0||item->m_iteminfo.m_nCurDur<count)return FALSE;
    const auto effect=cqyh::wargear::Data(item->m_pTemplate->m_nTemplateID);
    if(id){
        if(id<MONEYTYPE_COUNT)return FALSE;
        const ITEM_DATA* data=CDataManager<ITEM_DATA>::GetInstance().GetData(id);
        if(!data)return FALSE;type=data->m_byType;subtype=data->m_bySubType;
    }
    if(type!=ITEMTYPE_USABLE)return FALSE;
    return (effect.arrow&&subtype==ITEMSUBTYPE_USABLE_QUIVER)||
        (effect.tao&&(subtype==ITEMSUBTYPE_USABLE_RUNE||subtype==ITEMSUBTYPE_USABLE_GREY_POWDER||subtype==ITEMSUBTYPE_USABLE_YELLOW_POWDER));
}
INT32 CItemBag::WargearHitBonus(){auto* w=GetWargear();return w?cqyh::wargear::Data(w->m_pTemplate->m_nTemplateID).hitBonus:0;}
INT32 CItemBag::WargearFlatDamage(){auto* w=GetWargear();return w?cqyh::wargear::Data(w->m_pTemplate->m_nTemplateID).flat:0;}
void CItemBag::WargearHitRecovery(){
    auto* w=GetWargear();if(!w)return;
    const int heal=cqyh::wargear::Data(w->m_pTemplate->m_nTemplateID).hitHeal;
    const int missing=m_pOwner->GetAttr(catMaxHp)-m_pOwner->GetHp();
    if(heal>0&&missing>0){m_pOwner->ChangeHp((std::min)(heal,missing),0);ConsumeWargearDur(1);}
}

INT32 CItemBag::AddDestinyWeapon(INT32 nItemID, INT32 nLevel)
{
    if(nItemID!=cqyh::bicheng::Weapon(m_pOwner->GetClass())||nLevel<1||nLevel>7)return errItemCannotUse;
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(GetFreeSlots(CONSLOT_DEFAULT)<1)return errItemBagFull;
    Item* item=CItemMgr::GetInstance().GenerateItem(nItemID,1);
    if(!item)return errItemUnknown;
    if(!item->m_pTemplate||item->m_pTemplate->m_byType!=ITEMTYPE_EQUIP) {
        CItemMgr::GetInstance().DestroyItem(item);return errItemUnknown;
    }
    cqyh::bicheng::Initialize(item->m_iteminfo,nItemID,nLevel);
    item->m_iteminfo.m_byIdentified=IDENTIFY_TYPE_YES;
    const INT32 result=AddItem(item,ITEMLOG_ADD_DESTINY_WEAPON,1500069);
    if(result!=errSuccess) {
        const BOOL destroyed=CItemMgr::GetInstance().DestroyItem(item);LOG_CHECK_ERROR(destroyed);
    }
    return result;
}

INT32 CItemBag::ExchangeBichengItem(INT32 option)
{
    const auto recipe=cqyh::bicheng::Exchange(option);
    if(!recipe.reward)return errItemCannotUse;
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->IsFreeMode())return errFreeMode;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    auto* npc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    if(!npc||!npc->GetNpcData()||npc->GetNpcData()->nTemplateID!=6192)return errNpcNotFound;
    int result=m_pOwner->CanInteract(npc);if(result!=errSuccess)return result;
    if(GetItemCount(recipe.material,FALSE)<100)return errItemNotEnough;
    if(GetFreeSlots(CONSLOT_DEFAULT)<1)return errItemBagFull;
    Item* reward=CItemMgr::GetInstance().GenerateItem(recipe.reward,1);
    if(!reward)return errItemUnknown;
    // Delivery can fail; do it before consuming any currency/material.
    result=AddItem(reward,ITEMLOG_SCRIPT,6192);
    if(result!=errSuccess){CItemMgr::GetInstance().DestroyItem(reward);return result;}
    // Count was checked above and the world thread cannot interleave another request.
    result=DeleteItemId(recipe.material,100,ITEMLOG_SCRIPT,FALSE,6192);
    if(result!=errSuccess){
        DeleteItemPos(reward->m_iteminfo.m_byConSlot,reward->m_iteminfo.m_byItemSlot,1,ITEMLOG_SCRIPT,6192);
        return result;
    }
    return errSuccess;
}

// Upgrade equipment to the specified maximum level
INT32 CItemBag::EquipLevelUpToSpecifiedLevel(Item* item, INT32 nLevel)
{
    INT32 nResult = errItemUnknown;

    LOG_PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);  // Must be an equipment item

    switch (item->m_pTemplate->m_nTemplateID)
    {
    case 99900030:  // Destiny Blade
        item->m_iteminfo.m_byLevelupPhyPoint = nLevel;
        break;
    case 99900046:  // Destiny Staff
        item->m_iteminfo.m_byLevelupMagPoint = nLevel;
        break;
    case 99900047:  // Destiny Banner
        item->m_iteminfo.m_byLevelupTaoPoint = nLevel;
        break;
    }

    item->m_iteminfo.m_byLevelupTimes = nLevel;
    item->m_iteminfo.m_byIdentified = IDENTIFY_TYPE_YES;
    item->m_iteminfo.m_byLevelupTypeHidden = 0;
    item->m_iteminfo.m_byLevelupPointHidden = 0;

#ifndef _ROBOT
    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);
    CCliMessageHandler::GetInstance().DoSendWeaponLevelUpResult(m_pOwner, 1);

    if (item->m_pTemplate->m_byLog)
    {
        CCliMessageHandler::GetInstance().DoDLChangeItem(
            m_pOwner->GetServerGroup(),
            m_pOwner->GetObjID(),
            ITEMLOG_EQUIP_LEVELUP_SUCCEEDED,
            item->m_iteminfo);
    }
#endif

Exit0:
    return nResult;
}

// Upgrade weapon
INT32 CItemBag::WeaponLevelUpPutIn() { return _WeaponLevelUpPutIn(nullptr,nullptr); }
INT32 CItemBag::WeaponLevelUpPutInSelected(const UINT8 jewelry[6],const UINT8 ore[6]) {
    if(!jewelry||!ore)return errItemInvalidPos;
    return _WeaponLevelUpPutIn(jewelry,ore);
}
INT32 CItemBag::_WeaponLevelUpPutIn(const UINT8* jewelry,const UINT8* ore)
{
#ifdef _ROBOT
    return errItemUnknown;
#else
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->IsFreeMode())return errFreeMode;
    auto* npc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    if(!npc)return errNpcNotFound;
    int result=m_pOwner->CanInteract(npc);if(result!=errSuccess)return result;
    if(!npc->GetNpcData()->bInteractWeaponLevelUpPutIn)return errNpcNoSuchFunction;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(m_WeaponItem)return errItemLevelUpInProcess;
    auto* weapon=GetItem(CONSLOT_EQUIPPED,NES_MAIN_HAND);
    if(!weapon)return errItemNotFound;
    if(weapon->m_pTemplate->m_byType!=ITEMTYPE_EQUIP||weapon->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_WEAPON)return errItemCannotLevelup;
    if(weapon->m_iteminfo.m_nMaxDur<=2*EQUIP_DUR_MULTIPLIER)return errItemDurLow;
    if(weapon->m_iteminfo.m_byIdentified==IDENTIFY_TYPE_LEVEL_UP)return errItemWeaponNotTried;
    if(weapon->m_iteminfo.m_byIdentified!=IDENTIFY_TYPE_YES)return errItemNotIdentified;
    if(cqyh::weapon_points::Total(weapon->m_iteminfo)>=7){m_pOwner->Say(m_pOwner->GetObjID(),cltNormal,cqyh::user_feedback::UpgradeCap());return errItemNoConsumeUse;}
    if(GetMoney(MONEYTYPE_02)<WEAPON_LEVEL_UP_COST)return errItemNotEnoughMoneytype02;
    std::array<bool,256> selected{};
    const bool explicitSelection=jewelry&&ore;
    if(explicitSelection&&!cqyh::weapon_upgrade::Selection(jewelry,ore,selected))return errItemInvalidPos;
    auto isOre=[](const Item* item){return item&&item->m_pTemplate->m_byType==ITEMTYPE_MATERIAL&&item->m_pTemplate->m_bySubType==ITEMSUBTYPE_MATERIAL_WEAPON_LEVELUP;};
    auto isJewelry=[](const Item* item){if(!item||item->m_pTemplate->m_byType!=ITEMTYPE_EQUIP)return false;const int t=item->m_pTemplate->m_bySubType;return t==ITEMSUBTYPE_EQUIP_NECKLACE||t==ITEMSUBTYPE_EQUIP_RING||t==ITEMSUBTYPE_EQUIP_BRACELET;};
    // Missing, moved, duplicate or wrong-category inputs fail before any mutation.
    if(explicitSelection)for(unsigned i=0;i<6;++i){
        if(jewelry[i]!=255&&!isJewelry(GetItem(CONSLOT_DEFAULT,jewelry[i])))return errItemTypeMismatch;
        if(ore[i]!=255&&!isOre(GetItem(CONSLOT_DEFAULT,ore[i])))return errItemTypeMismatch;
    }
    std::vector<UINT8> consume;std::vector<int> purity;int best[5]{},second[5]{};std::array<long long,5> totals{};
    for(const auto& entry:m_cons[CONSLOT_DEFAULT]){
        const Item* item=entry.second;if(explicitSelection&&!selected[entry.first])continue;
        if(isOre(item)){
            const int value=item->m_pTemplate->m_byDurType==DURTYPE_PURITY?item->m_iteminfo.m_nCurDur:item->m_pTemplate->m_nDur;
            if(value<=0)return errItemNotEnoughBlackIron;
            purity.push_back(value);consume.push_back(entry.first);
        }else if(isJewelry(item)){
            const auto* data=static_cast<const EQUIP_DATA*>(item->m_pTemplate);
            for(int attr=0;attr<5;++attr){
                const int index=attr<3?attr*2:attr==3?16:18;
                int value=data->m_nFixAttr[index]+data->m_nFixAttr[index+1];
                // Add explicit flat random-attribute bonuses; no character buffs,
                // set bonuses, or percentage modifiers enter a consumed item score.
                for(int r=0;r<MAX_RANDOM_ATTR_COUNT+1;++r)if(item->m_iteminfo.GetRandomAttribute(r)){
                    const auto* extra=CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(item->m_iteminfo.GetRandomAttribute(r));
                    if(extra&&extra->m_nKey==cmi_A&&(extra->m_nParam[0]==catPhyAtk+attr*2||extra->m_nParam[0]==catMaxPhyAtk+attr*2))
                        value+=extra->m_nParam[1];
                }
                totals[attr]+=value;
                if(item->m_pTemplate->m_bySubType==ITEMSUBTYPE_EQUIP_BRACELET)++value;
                if(value>best[attr]){second[attr]=best[attr];best[attr]=value;}else if(value>second[attr])second[attr]=value;
            }
            consume.push_back(entry.first);
        }
    }
    if(purity.empty())return errItemNotEnoughBlackIron;
    std::sort(purity.begin(),purity.end(),std::greater<int>());
    const int count=(std::min)(6,int(purity.size()));const int effective=(std::min)(5,count);
    int sum=0;for(int i=0;i<count;++i)sum+=purity[i];
    const int durability=round_div(effective*count*5+effective*sum,count*5);
    const int kind=cqyh::weapon_upgrade::Attribute(totals,g_Random(60));
    int score[5];for(int i=0;i<5;++i)score[i]=round_div(best[i],5)+best[i]+round_div(second[i],3);
    // All checks/calculation are complete. The world thread owns these slots;
    // no script or asynchronous operation is interleaved with this commit.
    result=SubMoney(MONEYTYPE_02,WEAPON_LEVEL_UP_COST,MONEYLOG_EQUIP_LEVELUP,0);
    if(result!=errSuccess)return result;
    result=RemoveItem(CONSLOT_EQUIPPED,NES_MAIN_HAND,ITEMLOG_EQUIP_LEVELUP);
    if(result!=errSuccess){AddMoney(MONEYTYPE_02,WEAPON_LEVEL_UP_COST,MONEYLOG_EQUIP_LEVELUP,0);return result;}
    weapon->SetPos(CONSLOT_WEAPON_LEVEL_UP,0);m_WeaponItem=weapon;
    m_nWeaponDur=durability;m_nWeaponPhy=cqyh::weapon_points::Escrow(kind,score[kind-1]);m_nWeaponMag=score[1];m_nWeaponTao=score[2];
    m_dwWeaponLevelUpStartTime=CGameWorld::GetInstance().GetGameTime();m_byMailNotified=0;
    weapon->m_iteminfo.m_dwCostMoney+=WEAPON_LEVEL_UP_COST;
    for(UINT8 slot:consume){const int deleted=DeleteItemPos(CONSLOT_DEFAULT,slot,1,ITEMLOG_EQUIP_LEVELUP,0);LOG_CHECK_ERROR(deleted==errSuccess);}
    CheckWeight();
    CCliMessageHandler::GetInstance().DoSyncRoleAvatar(m_pOwner,CONSLOT_EQUIPPED,NES_MAIN_HAND,0,0);
    CCliMessageHandler::GetInstance().DoSendWeaponLevelUpPutIn(m_pOwner);
    return errSuccess;
#endif
}

// Retrieve weapon (wait 2 hours)
INT32 CItemBag::WeaponLevelUpTakeOut()
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else

    INT32 nResult = errItemUnknown;
    INT32 AbilCode = -1;
    UINT32 factor = 0;
    int score=0;
    ItemInfo savedInfo;
    bool paid=false;
    CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

    nResult = m_pOwner->CanInteract(npc);
    PROCESS_ERROR(nResult == errSuccess);

    LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractWeaponLevelUpTakeOut, errNpcNoSuchFunction); // NPC does not provide this function
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);                    // Operating a stall
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);                     // Trading
    PROCESS_ERROR_RET_CODE(m_WeaponItem, errItemNoLevelUp);                                             // No weapon upgrade is in progress

    LOG_PROCESS_ERROR(m_WeaponItem->m_pTemplate->m_byType == ITEMTYPE_EQUIP &&                          // 
        m_WeaponItem->m_pTemplate->m_bySubType == ITEMSUBTYPE_EQUIP_WEAPON);                            // 

    LOG_PROCESS_ERROR(m_WeaponItem->m_iteminfo.m_byIdentified == IDENTIFY_TYPE_YES);                    // Identified

    PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);                          // Bag is full

    // The required time has not elapsed
    if (CGameWorld::GetInstance().GetGameTime() - m_dwWeaponLevelUpStartTime < WEAPON_LEVEL_UP_TIME)
    {
#ifndef _ROBOT
        m_pOwner->ErrorCodeNotify(errItemLevelUpNotFinished,
            WEAPON_LEVEL_UP_TIME - (CGameWorld::GetInstance().GetGameTime() - m_dwWeaponLevelUpStartTime), 0);
#endif
        return errSuccess;
    }

    savedInfo=m_WeaponItem->m_iteminfo;
    m_WeaponItem->m_iteminfo.m_byLevelupTypeHidden=0;
    m_WeaponItem->m_iteminfo.m_byLevelupPointHidden=0;
    // Begin calculations translated from code provided by engineer Shu
    {
        // Calculate durability - new code
        if (m_nWeaponDur >= 0 && m_nWeaponDur <= 8)
        {
            // Low-purity penalty: deduct 4 maximum durability
            if (m_WeaponItem->m_iteminfo.m_nMaxDur > 4 * EQUIP_DUR_MULTIPLIER)
                m_WeaponItem->m_iteminfo.m_nMaxDur -= 4 * EQUIP_DUR_MULTIPLIER;
            else
                m_WeaponItem->m_iteminfo.m_nMaxDur = (INT16)round_div(m_WeaponItem->m_iteminfo.m_nMaxDur, 2);

            if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
                m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
        }
        else if (m_nWeaponDur >= 9 && m_nWeaponDur <= 15)
        {
            // Medium-low purity: chance to lose 3 maximum durability
            if (g_Random(m_nWeaponDur) < 6)
            {
                if (m_WeaponItem->m_iteminfo.m_nMaxDur > 3 * EQUIP_DUR_MULTIPLIER)
                    m_WeaponItem->m_iteminfo.m_nMaxDur -= 3 * EQUIP_DUR_MULTIPLIER;

                if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
                    m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
            }
        }
        else if (m_nWeaponDur >= 16 && m_nWeaponDur <= 24)
        {
            // Medium purity: chance to lose 2 maximum durability
            if (g_Random(m_nWeaponDur) < 6)
            {
                if (m_WeaponItem->m_iteminfo.m_nMaxDur > 2 * EQUIP_DUR_MULTIPLIER)
                    m_WeaponItem->m_iteminfo.m_nMaxDur -= 2 * EQUIP_DUR_MULTIPLIER;

                if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
                    m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
            }
        }
        else if (m_nWeaponDur >= 25 && m_nWeaponDur <= 29)
        {
            // High purity: chance to lose 1 maximum durability
            if (g_Random(m_nWeaponDur) < 6)
            {
                if (m_WeaponItem->m_iteminfo.m_nMaxDur > 1 * EQUIP_DUR_MULTIPLIER)
                    m_WeaponItem->m_iteminfo.m_nMaxDur -= 1 * EQUIP_DUR_MULTIPLIER;

                if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
                    m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
            }
        }
        else if (m_nWeaponDur >= 30 && m_nWeaponDur <= 255)
        {
            // Very high purity: no durability loss (six ores of purity 26 or six of purity 25)
        }

        // Calculate durability - original code; the configured value ranges are unreasonable
        //if (m_nWeaponDur >= 0 && m_nWeaponDur <= 8)
        //{
        //    if (m_WeaponItem->m_iteminfo.m_nMaxDur > 3 * EQUIP_DUR_MULTIPLIER)
        //        m_WeaponItem->m_iteminfo.m_nMaxDur -= 3 * EQUIP_DUR_MULTIPLIER;
        //    else
        //        m_WeaponItem->m_iteminfo.m_nMaxDur = (INT16)round_div(m_WeaponItem->m_iteminfo.m_nMaxDur, 2);
        //
        //    if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
        //        m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
        //}
        //else if (m_nWeaponDur >= 9 && m_nWeaponDur <= 15)
        //{
        //    if (g_Random(m_nWeaponDur) < 6)
        //    {
        //        if (m_WeaponItem->m_iteminfo.m_nMaxDur > EQUIP_DUR_MULTIPLIER)
        //            m_WeaponItem->m_iteminfo.m_nMaxDur -= EQUIP_DUR_MULTIPLIER;
        //
        //        if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
        //            m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
        //    }
        //}
        //else if (m_nWeaponDur >= 18 && m_nWeaponDur <= 255)
        //{
        //    INT32 random_number = g_Random(m_nWeaponDur);
        //
        //    if (random_number >= 0 && random_number <= 4)
        //        if (m_WeaponItem->m_iteminfo.m_nMaxDur > EQUIP_DUR_MULTIPLIER)
        //            m_WeaponItem->m_iteminfo.m_nMaxDur -= EQUIP_DUR_MULTIPLIER;
        //
        //    if (random_number >= 5 && random_number <= 7)
        //        if (m_WeaponItem->m_iteminfo.m_nMaxDur > 2 * EQUIP_DUR_MULTIPLIER)
        //            m_WeaponItem->m_iteminfo.m_nMaxDur -= 2 * EQUIP_DUR_MULTIPLIER;
        //
        //    if (random_number >= 8 && random_number <= 255)
        //        if (m_WeaponItem->m_iteminfo.m_nMaxDur > 4 * EQUIP_DUR_MULTIPLIER)
        //            m_WeaponItem->m_iteminfo.m_nMaxDur -= 4 * EQUIP_DUR_MULTIPLIER;
        //
        //    if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
        //        m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
        //}
    }

    //Calculate added attributes
    // The escrow winner determines the attribute; success-rate settings only determine success.
    m_WeaponItem->m_iteminfo.m_byIdentified = IDENTIFY_TYPE_LEVEL_UP;

    if (m_WeaponItem->m_iteminfo.m_byLevelupTimes < 255)
        m_WeaponItem->m_iteminfo.m_byLevelupTimes++;

    AbilCode=cqyh::weapon_points::Tagged(m_nWeaponPhy)?cqyh::weapon_points::Kind(m_nWeaponPhy):
        cqyh::weapon_upgrade::Attribute(m_nWeaponPhy,m_nWeaponMag,m_nWeaponTao,g_Random(6));
    score=cqyh::weapon_points::Tagged(m_nWeaponPhy)?cqyh::weapon_points::Score(m_nWeaponPhy):
        AbilCode==1?m_nWeaponPhy:AbilCode==2?m_nWeaponMag:m_nWeaponTao;
    factor=_Min(85,_Min(11,score)*7+10)+m_WeaponItem->m_iteminfo.m_byLuck;
    if(WsWeaponUpgradeSucceeds(savedInfo,factor)){
        m_WeaponItem->m_iteminfo.m_byLevelupTypeHidden=static_cast<UINT8>(AbilCode);
        m_WeaponItem->m_iteminfo.m_byLevelupPointHidden=1;
        if(factor>63&&g_Random(30)==0)m_WeaponItem->m_iteminfo.m_byLevelupPointHidden=2;
        if(factor>79&&g_Random(200)==0)m_WeaponItem->m_iteminfo.m_byLevelupPointHidden=3;
    }
    //End of calculations

#ifdef _DEBUG
#ifndef _ROBOT
    char debug_string[1024];
    static constexpr char result_string[6][5] =
    {
        "n/a",
        "phy",
        "mag",
        "tao",
        "stab",
        "arch"
    };
    snprintf(debug_string, 1024, "TakeOut: factor=%d, result=%s+%d",
        factor,
        result_string[m_WeaponItem->m_iteminfo.m_byLevelupTypeHidden],
        m_WeaponItem->m_iteminfo.m_byLevelupPointHidden);
    m_pOwner->Say(cctScreen, cltNormal, debug_string);
#endif
#endif

    nResult = AddItem(m_WeaponItem, ITEMLOG_EQUIP_LEVELUP, 0);
    if(nResult!=errSuccess){
        m_WeaponItem->m_iteminfo=savedInfo;
        if(paid)AddMoney(MONEYTYPE_02,100000,MONEYLOG_EQUIP_LEVELUP_TAKE_OUT_IMMEDIATELY,0);
        return nResult;
    }
    CCliMessageHandler::GetInstance().DoSendWeaponLevelUpTakeOut(m_pOwner);

    m_WeaponItem = NULL;
    m_dwWeaponLevelUpStartTime = 0;
    m_nWeaponDur = 0;
    m_nWeaponPhy = 0;
    m_nWeaponMag = 0;
    m_nWeaponTao = 0;

    return errSuccess;

Exit0:
    return nResult;
#endif
}

// Retrieve immediately (costs 100,000 gold)
INT32 CItemBag::WeaponLevelUpTakeOutImmediately(){return WeaponLevelUpTakeOutMode(FALSE);}
INT32 CItemBag::WeaponLevelUpTakeOutProtected(){return WeaponLevelUpTakeOutMode(TRUE);}
INT32 CItemBag::WeaponLevelUpTakeOutMode(BOOL protectedReturn)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else

    INT32 nResult = errItemUnknown;
    INT32 AbilCode = -1;
    UINT32 factor = 0;
    int score=0;
    ItemInfo savedInfo;
    bool paid=false;bool protectedFailure=false;
    const INT32 returnFee=protectedReturn?3000000:100000;
    CNpc* npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

    nResult = m_pOwner->CanInteract(npc);
    PROCESS_ERROR(nResult == errSuccess);

    PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= returnFee, errItemNotEnoughMoneytype02);
    LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractWeaponLevelUpTakeOut, errNpcNoSuchFunction);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    PROCESS_ERROR_RET_CODE(m_WeaponItem, errItemNoLevelUp);
    LOG_PROCESS_ERROR(m_WeaponItem->m_pTemplate->m_byType == ITEMTYPE_EQUIP && m_WeaponItem->m_pTemplate->m_bySubType == ITEMSUBTYPE_EQUIP_WEAPON);
    LOG_PROCESS_ERROR(m_WeaponItem->m_iteminfo.m_byIdentified == IDENTIFY_TYPE_YES);
    PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);

    // Deduct gold
    nResult = SubMoney(MONEYTYPE_02, returnFee, MONEYLOG_EQUIP_LEVELUP_TAKE_OUT_IMMEDIATELY, 0);
    LOG_PROCESS_ERROR(nResult == errSuccess);
    paid=true;

    savedInfo=m_WeaponItem->m_iteminfo;
    m_WeaponItem->m_iteminfo.m_byLevelupTypeHidden=0;
    m_WeaponItem->m_iteminfo.m_byLevelupPointHidden=0;
    // Begin calculations translated from code provided by engineer Shu
    {
        // Calculate durability - new code
        if (m_nWeaponDur >= 0 && m_nWeaponDur <= 8)
        {
            // Low-purity penalty: deduct 4 maximum durability
            if (m_WeaponItem->m_iteminfo.m_nMaxDur > 4 * EQUIP_DUR_MULTIPLIER)
                m_WeaponItem->m_iteminfo.m_nMaxDur -= 4 * EQUIP_DUR_MULTIPLIER;
            else
                m_WeaponItem->m_iteminfo.m_nMaxDur = (INT16)round_div(m_WeaponItem->m_iteminfo.m_nMaxDur, 2);

            if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
                m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
        }
        else if (m_nWeaponDur >= 9 && m_nWeaponDur <= 15)
        {
            // Medium-low purity: chance to lose 3 maximum durability
            if (g_Random(m_nWeaponDur) < 6)
            {
                if (m_WeaponItem->m_iteminfo.m_nMaxDur > 3 * EQUIP_DUR_MULTIPLIER)
                    m_WeaponItem->m_iteminfo.m_nMaxDur -= 3 * EQUIP_DUR_MULTIPLIER;

                if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
                    m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
            }
        }
        else if (m_nWeaponDur >= 16 && m_nWeaponDur <= 24)
        {
            // Medium purity: chance to lose 2 maximum durability
            if (g_Random(m_nWeaponDur) < 6)
            {
                if (m_WeaponItem->m_iteminfo.m_nMaxDur > 2 * EQUIP_DUR_MULTIPLIER)
                    m_WeaponItem->m_iteminfo.m_nMaxDur -= 2 * EQUIP_DUR_MULTIPLIER;

                if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
                    m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
            }
        }
        else if (m_nWeaponDur >= 25 && m_nWeaponDur <= 29)
        {
            // High purity: chance to lose 1 maximum durability
            if (g_Random(m_nWeaponDur) < 6)
            {
                if (m_WeaponItem->m_iteminfo.m_nMaxDur > 1 * EQUIP_DUR_MULTIPLIER)
                    m_WeaponItem->m_iteminfo.m_nMaxDur -= 1 * EQUIP_DUR_MULTIPLIER;

                if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
                    m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
            }
        }
        else if (m_nWeaponDur >= 30 && m_nWeaponDur <= 255)
        {
            // Very high purity: no durability loss (six ores of purity 26 or six of purity 25)
        }

        // Calculate durability - original code; the configured value ranges are unreasonable
        //if (m_nWeaponDur >= 0 && m_nWeaponDur <= 8)
        //{
        //    if (m_WeaponItem->m_iteminfo.m_nMaxDur > 3 * EQUIP_DUR_MULTIPLIER)
        //        m_WeaponItem->m_iteminfo.m_nMaxDur -= 3 * EQUIP_DUR_MULTIPLIER;
        //    else
        //        m_WeaponItem->m_iteminfo.m_nMaxDur = (INT16)round_div(m_WeaponItem->m_iteminfo.m_nMaxDur, 2);
        //
        //    if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
        //        m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
        //}
        //else if (m_nWeaponDur >= 9 && m_nWeaponDur <= 15)
        //{
        //    if (g_Random(m_nWeaponDur) < 6)
        //    {
        //        if (m_WeaponItem->m_iteminfo.m_nMaxDur > EQUIP_DUR_MULTIPLIER)
        //            m_WeaponItem->m_iteminfo.m_nMaxDur -= EQUIP_DUR_MULTIPLIER;
        //
        //        if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
        //            m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
        //    }
        //}
        //else if (m_nWeaponDur >= 18 && m_nWeaponDur <= 255)
        //{
        //    INT32 random_number = g_Random(m_nWeaponDur);
        //
        //    if (random_number >= 0 && random_number <= 4)
        //        if (m_WeaponItem->m_iteminfo.m_nMaxDur > EQUIP_DUR_MULTIPLIER)
        //            m_WeaponItem->m_iteminfo.m_nMaxDur -= EQUIP_DUR_MULTIPLIER;
        //
        //    if (random_number >= 5 && random_number <= 7)
        //        if (m_WeaponItem->m_iteminfo.m_nMaxDur > 2 * EQUIP_DUR_MULTIPLIER)
        //            m_WeaponItem->m_iteminfo.m_nMaxDur -= 2 * EQUIP_DUR_MULTIPLIER;
        //
        //    if (random_number >= 8 && random_number <= 255)
        //        if (m_WeaponItem->m_iteminfo.m_nMaxDur > 4 * EQUIP_DUR_MULTIPLIER)
        //            m_WeaponItem->m_iteminfo.m_nMaxDur -= 4 * EQUIP_DUR_MULTIPLIER;
        //
        //    if (m_WeaponItem->m_iteminfo.m_nCurDur > m_WeaponItem->m_iteminfo.m_nMaxDur)
        //        m_WeaponItem->m_iteminfo.m_nCurDur = m_WeaponItem->m_iteminfo.m_nMaxDur;
        //}
    }

    //Calculate added attributes
    // The escrow winner determines the attribute; success-rate settings only determine success.
    m_WeaponItem->m_iteminfo.m_byIdentified = IDENTIFY_TYPE_LEVEL_UP;
    if (m_WeaponItem->m_iteminfo.m_byLevelupTimes < 255)
        m_WeaponItem->m_iteminfo.m_byLevelupTimes++;

    // Decode new five-attribute escrow, or preserve an existing legacy escrow.
    AbilCode=cqyh::weapon_points::Tagged(m_nWeaponPhy)?cqyh::weapon_points::Kind(m_nWeaponPhy):
        cqyh::weapon_upgrade::Attribute(m_nWeaponPhy,m_nWeaponMag,m_nWeaponTao,g_Random(6));
    score=cqyh::weapon_points::Tagged(m_nWeaponPhy)?cqyh::weapon_points::Score(m_nWeaponPhy):
        AbilCode==1?m_nWeaponPhy:AbilCode==2?m_nWeaponMag:m_nWeaponTao;
    factor=_Min(85,_Min(11,score)*7+10)+m_WeaponItem->m_iteminfo.m_byLuck;
    if(WsWeaponUpgradeSucceeds(savedInfo,factor)){
        m_WeaponItem->m_iteminfo.m_byLevelupTypeHidden=static_cast<UINT8>(AbilCode);
        m_WeaponItem->m_iteminfo.m_byLevelupPointHidden=1;
        if(factor>63&&g_Random(30)==0)m_WeaponItem->m_iteminfo.m_byLevelupPointHidden=2;
        if(factor>79&&g_Random(200)==0)m_WeaponItem->m_iteminfo.m_byLevelupPointHidden=3;
    }
    //End of calculations

#ifdef _DEBUG
#ifndef _ROBOT
    char debug_string[1024];
    static constexpr char result_string[6][5] =
    {
        "n/a",
        "phy",
        "mag",
        "tao",
        "stab",
        "arch"
    };
    snprintf(debug_string, 1024, "TakeOut: factor=%d, result=%s+%d",
        factor,
        result_string[m_WeaponItem->m_iteminfo.m_byLevelupTypeHidden],
        m_WeaponItem->m_iteminfo.m_byLevelupPointHidden);
    m_pOwner->Say(cctScreen, cltNormal, debug_string);
#endif
#endif

    // Keep every result unidentified until the real first weapon strike.
    // The high bit is native-only pending-trial protection and is persisted
    // by the existing hidden byte. Gate strips both hidden bytes from WS.
    protectedFailure=protectedReturn&&(m_WeaponItem->m_iteminfo.m_byLevelupTypeHidden<1||m_WeaponItem->m_iteminfo.m_byLevelupTypeHidden>5
        ||cqyh::weapon_points::Total(savedInfo)>=7);
    if(protectedFailure){
        m_WeaponItem->m_iteminfo=savedInfo;
        m_WeaponItem->m_iteminfo.m_byIdentified=IDENTIFY_TYPE_LEVEL_UP;
        m_WeaponItem->m_iteminfo.m_byLevelupTypeHidden=0;
        m_WeaponItem->m_iteminfo.m_byLevelupPointHidden=0;
    }
    if(protectedReturn)m_WeaponItem->m_iteminfo.m_byLevelupPointHidden|=0x80;
    nResult = AddItem(m_WeaponItem, ITEMLOG_EQUIP_LEVELUP, 0);
    if(nResult!=errSuccess){
        m_WeaponItem->m_iteminfo=savedInfo;
        if(paid)AddMoney(MONEYTYPE_02,returnFee,MONEYLOG_EQUIP_LEVELUP_TAKE_OUT_IMMEDIATELY,0);
        return nResult;
    }
    CCliMessageHandler::GetInstance().DoSendWeaponLevelUpTakeOut(m_pOwner);
    if(protectedReturn)m_pOwner->Say(m_pOwner->GetObjID(),cltNormal,reinterpret_cast<const char*>(u8"已支付300万金币取回武器，请装备后试刀确认强化结果。"));

    m_WeaponItem = NULL;
    m_dwWeaponLevelUpStartTime = 0;
    m_nWeaponDur = 0;
    m_nWeaponPhy = 0;
    m_nWeaponMag = 0;
    m_nWeaponTao = 0;

    return errSuccess;

Exit0:
    return nResult;
#endif
}

// Test weapon
void CItemBag::OnPhyAttack()
{
    Item* weapon = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);

    if (weapon && weapon->m_iteminfo.m_byIdentified == IDENTIFY_TYPE_LEVEL_UP)
    {
        // Calculate total upgrade points
        INT32 nTotalPoint = cqyh::weapon_points::Total(weapon->m_iteminfo);

        // Maximum total is 7 points; hidden attributes contribute 1-3 points; no hidden points means upgrade failure
        if (nTotalPoint >= 7 ||
            weapon->m_iteminfo.m_byLevelupTypeHidden < 1 ||
            weapon->m_iteminfo.m_byLevelupTypeHidden > 5)
        {
            if(weapon->m_iteminfo.m_byLevelupPointHidden&0x80){
                weapon->m_iteminfo.m_byIdentified=IDENTIFY_TYPE_YES;
                weapon->m_iteminfo.m_byLevelupTypeHidden=0;
                weapon->m_iteminfo.m_byLevelupPointHidden=0;
#ifndef _ROBOT
                CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,weapon);
                CCliMessageHandler::GetInstance().DoSendWeaponLevelUpResult(m_pOwner,0);
                m_pOwner->Say(m_pOwner->GetObjID(),cltNormal,reinterpret_cast<const char*>(u8"试刀失败，300万金币保护已生效，武器未破碎，原强化等级保持不变。"));
                CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
#endif
                return;
            }
            // Unprotected trial retains its original break-on-failure rule.
            DeleteItemPos(CONSLOT_EQUIPPED, NES_MAIN_HAND, 1, ITEMLOG_EQUIP_LEVELUP_FAILED, 0);

#ifndef _ROBOT
            CCliMessageHandler::GetInstance().DoSendWeaponLevelUpResult(m_pOwner, 0);
            CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
#endif
            return;
        }

        if (weapon->m_iteminfo.m_nCurDur > 0)
            weapon->OnUnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);

        // Reference trial grants exactly one point to its selected attribute.
        weapon->m_iteminfo.m_byLevelupPointHidden = 1;
        // Upgrade points
        LOG_CHECK_ERROR(cqyh::weapon_points::Increment(weapon->m_iteminfo,weapon->m_iteminfo.m_byLevelupTypeHidden));

        // Equip item
        if (weapon->m_iteminfo.m_nCurDur > 0)
            weapon->OnEquip(m_pOwner, m_refine_levels[NES_MAIN_HAND], m_pOwner->GetClass(), NES_MAIN_HAND);

        weapon->m_iteminfo.m_byIdentified = IDENTIFY_TYPE_YES;
        weapon->m_iteminfo.m_byLevelupTypeHidden = 0;
        weapon->m_iteminfo.m_byLevelupPointHidden = 0;

#ifndef _ROBOT
        cqyh::achievement::RecordCount(m_pOwner, cqyh::achievement::WeaponUpgradeSuccesses);
        cqyh::achievement::RecordHighest(m_pOwner, cqyh::achievement::HighestWeaponUpgrade,
            cqyh::weapon_points::Total(weapon->m_iteminfo));
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, weapon);
        CCliMessageHandler::GetInstance().DoSendWeaponLevelUpResult(m_pOwner, 1);
        CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);

        if (weapon->m_pTemplate->m_byLog)
        {
            CCliMessageHandler::GetInstance().DoDLChangeItem(
                m_pOwner->GetServerGroup(),
                m_pOwner->GetObjID(),
                ITEMLOG_EQUIP_LEVELUP_SUCCEEDED,
                weapon->m_iteminfo);
        }
#endif
    }

Exit0:
    return;
}

// Decompose
INT32 CItemBag::Decompose(UINT8 conslot, UINT8 itemslot)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else

    INT32 nResult = errItemUnknown;
    Item* item = GetItem(conslot, itemslot);
    INT32 original_itemid = 0;
    const DECOMPOSE_DATA* de_data = NULL;
    INT32 total_count = 0;
    INT32 itemid[MAX_DECOMPOSE_ITEM_COUNT], itemcount[MAX_DECOMPOSE_ITEM_COUNT];
    memset(itemid, 0, sizeof(itemid));
    memset(itemcount, 0, sizeof(itemcount));

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(_CheckValidItemPos(conslot, itemslot), errItemInvalidPos);
    LOG_PROCESS_ERROR_RET_CODE(item, errItemNotFound);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == ITEMTYPE_EQUIP || item->m_pTemplate->m_byType == ITEMTYPE_SPELLBOOK);
    LOG_PROCESS_ERROR_RET_CODE(((const EQUIP_DATA*)(item->m_pTemplate))->m_nCanDecompose, errItemCannotDecompose);
    LOG_PROCESS_ERROR(conslot == CONSLOT_DEFAULT);
    LOG_PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) >= MAX_DECOMPOSE_ITEM_COUNT - 1, errItemBagFull);

    de_data = CDataManager<DECOMPOSE_DATA>::GetInstance().GetData(item->m_iteminfo.m_nTemplateID);
    if(!de_data){
        const int equivalent=cqyh::supply::EquivalentRecipe(item->m_iteminfo.m_nTemplateID);
        if(equivalent)de_data=CDataManager<DECOMPOSE_DATA>::GetInstance().GetData(equivalent);
    }
    LOG_PROCESS_ERROR(de_data);

    // Never consume the source when a configured reward group is absent.
    {
        bool configured = false;
        for (int i=0;i<MAX_DECOMPOSE_ITEM_COUNT;++i) {
            const auto& line=de_data->m_data[i];
            if(line.nDropChance<=0)continue;
            auto group=CDropManager::GetInstance().GetData(line.nDropGroupID);
            PROCESS_ERROR_RET_CODE(group && group->m_bEnabled,errItemCannotDecompose);
            configured=true;
        }
        PROCESS_ERROR_RET_CODE(configured,errItemCannotDecompose);
    }
    CStatistic::GetInstance().OnDecomposeItem(m_pOwner, item->m_pTemplate->m_byColor, 1);

    original_itemid = item->m_pTemplate->m_nTemplateID;
    PROCESS_ERROR_RET_CODE(DeleteItemPos(conslot, itemslot, 1, ITEMLOG_DECOMPOSE, 0)==errSuccess,errItemCannotDecompose);

    for (UINT8 i = 0; i < MAX_DECOMPOSE_ITEM_COUNT; i++)
    {
        DropContent drop_content = { 0 };

        CDropGenerator::GetInstance().GenerateDropContentFromDropChanceData(
            m_pOwner->GetServerGroup(), de_data->m_data + i, drop_content, RATE_MAX);

        if (drop_content.m_type == DropContent::DROP_MONEY)
        {
            itemid[total_count] = drop_content.m_money.moneytype;
            itemcount[total_count++] = drop_content.m_money.count;
            AddMoney(drop_content.m_money.moneytype, drop_content.m_money.count, MONEYLOG_DECOMPOSE, 0);
        }
        else if (drop_content.m_type == DropContent::DROP_ITEM)
        {
            itemid[total_count] = drop_content.m_item->m_pTemplate->m_nTemplateID;
            itemcount[total_count++] = drop_content.m_item->m_pTemplate->m_byDurType == DURTYPE_STACK ? drop_content.m_item->m_iteminfo.m_nCurDur : 1;
            INT32 nRetCode = AddItem(drop_content.m_item, ITEMLOG_DECOMPOSE, 0);
            if (nRetCode != errSuccess)
            {
                BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(drop_content.m_item);
                LOG_CHECK_ERROR(bItemRet);
                LOG_CHECK_ERROR(FALSE);
            }
        }
    }

    CCliMessageHandler::GetInstance().DoSendDecomposeResult(m_pOwner, errSuccess, original_itemid, itemid, itemcount);

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

// Craft
INT32 CItemBag::Compose(INT32 formulaid)
{
#ifdef _ROBOT
    // TODO
    return errItemUnknown;
#else

    if(formulaid==90649301||formulaid==90649302)return _WsScholarCompound(formulaid);

    INT32 nResult = errItemUnknown;
    const COMPOSE_DATA* co_data = NULL;
    const ITEM_DATA* item_data = NULL;
    BOOL is_double = FALSE;

    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    LOG_PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) >= 2, errItemBagFull);
    LOG_PROCESS_ERROR(formulaid > 0);

    co_data = CDataManager<COMPOSE_DATA>::GetInstance().GetData(formulaid);
    LOG_PROCESS_ERROR(co_data);

    item_data = GetItemData(co_data->m_nItemID);
    LOG_PROCESS_ERROR(item_data);

    if (co_data->m_nMoney > 0)
        LOG_PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= co_data->m_nMoney, errItemNotEnoughMoneytype02);

    for (UINT8 i = 0; i < MAX_COMPOSE_ITEM_COUNT; i++)
    {
        if (co_data->m_nRequireItemID[i] > 0 && co_data->m_nRequireItemCount[i] > 0)
            LOG_PROCESS_ERROR_RET_CODE(GetItemCount(co_data->m_nRequireItemID[i]) >= co_data->m_nRequireItemCount[i], errItemComposeError);
    }

    if (co_data->m_nMoney > 0)
    {
        nResult = SubMoney(MONEYTYPE_02, co_data->m_nMoney, MONEYLOG_COMPOSE, 0);
        LOG_PROCESS_ERROR(nResult == errSuccess);
    }

    for (UINT8 i = 0; i < MAX_COMPOSE_ITEM_COUNT; i++)
    {
        if (co_data->m_nRequireItemID[i] > 0 && co_data->m_nRequireItemCount[i] > 0)
        {
            nResult = DeleteItemId(co_data->m_nRequireItemID[i], co_data->m_nRequireItemCount[i], ITEMLOG_COMPOSE, FALSE, 0);
            LOG_PROCESS_ERROR(nResult == errSuccess);
        }
    }

    AddItem(co_data->m_nItemID, 1, ITEMLOG_COMPOSE, 0, FALSE);

    if (g_Random(RATE_MAX) < co_data->m_dwDoubleRate)
    {
        is_double = TRUE;
        AddItem(co_data->m_nItemID, 1, ITEMLOG_COMPOSE, 0, FALSE);
        CCliMessageHandler::GetInstance().DoSendComposeResult(m_pOwner, 2, co_data->m_nItemID);
    }
    else
    {
        CCliMessageHandler::GetInstance().DoSendComposeResult(m_pOwner, 1, co_data->m_nItemID);
    }

    CStatistic::GetInstance().OnComposeItem(m_pOwner, item_data->m_byColor, 1);

    //Server-wide announcement
    if (co_data->m_nBroadCast)
    {
        char szBroadcast[1024];
        const char* pcszFormat = NULL;
        if (is_double)
            pcszFormat = CGameWorld::GetInstance().GetString(essItemComposeSuccessDouble);
        else
            pcszFormat = CGameWorld::GetInstance().GetString(essItemComposeSuccess);
        LOG_CHECK_ERROR(pcszFormat);

        if (pcszFormat)
        {
            snprintf(szBroadcast, 1024, "<#P0:<#PN:%s>><#P1:%d><#T:%s>", m_pOwner->GetName(), item_data->m_nTemplateID, pcszFormat);
        }
        else
        {
            strxcpy(szBroadcast, "cannot found essItemComposeSuccess/essItemComposeSuccessDouble", sizeof(szBroadcast));
        }
        m_pOwner->Say(cctGroup, cltTvShow, szBroadcast);
    }

    return errSuccess;

Exit0:
    return nResult;

#endif // _ROBOT
}

void CItemBag::OpenHeroContainers(void)
{
#ifndef _ROBOT
    m_con_sizes[CONSLOT_HERO_EQUIPPED] = MAX_CONTAINER_SIZE[CONSLOT_HERO_EQUIPPED];
    m_con_sizes[CONSLOT_HERO_EQUIPMENT] = MAX_CONTAINER_SIZE[CONSLOT_HERO_EQUIPMENT];

    if (!m_pOwner->IsLoading())
    {
        CCliMessageHandler::GetInstance().DoSendContainerSizeChange(m_pOwner, CONSLOT_HERO_EQUIPPED, m_con_sizes[CONSLOT_HERO_EQUIPPED]);
        CCliMessageHandler::GetInstance().DoSendContainerSizeChange(m_pOwner, CONSLOT_HERO_EQUIPMENT, m_con_sizes[CONSLOT_HERO_EQUIPMENT]);
    }

#endif // _ROBOT
}

void CItemBag::ApplyHeroEquipments(void)
{
#ifndef _ROBOT
    CHero* poHero = m_pOwner->GetHero();
    LOG_PROCESS_ERROR(poHero);

    for (Container::iterator itr = m_cons[CONSLOT_HERO_EQUIPPED].begin(); itr != m_cons[CONSLOT_HERO_EQUIPPED].end(); ++itr)
    {
        Item* item = itr->second;
        LOG_PROCESS_ERROR(item);

        item->OnEquip(poHero, 0, 0, 0);
    }

Exit0:
    return;

#endif // _ROBOT
}

void CItemBag::CloseHeroContainers(void)
{
#ifndef _ROBOT
    m_con_sizes[CONSLOT_HERO_EQUIPPED] = 0;
    m_con_sizes[CONSLOT_HERO_EQUIPMENT] = 0;

    if (!m_pOwner->IsLoading())
    {
        CCliMessageHandler::GetInstance().DoSendContainerSizeChange(m_pOwner, CONSLOT_HERO_EQUIPPED, m_con_sizes[CONSLOT_HERO_EQUIPPED]);
        CCliMessageHandler::GetInstance().DoSendContainerSizeChange(m_pOwner, CONSLOT_HERO_EQUIPMENT, m_con_sizes[CONSLOT_HERO_EQUIPMENT]);
    }

#endif // _ROBOT
}

INT32 CItemBag::GetSetItemCountBefore(const SET_DATA* data, INT32 itemid, UINT8 itemslot)
{
    INT32 set_item_count = 0;

    for (INT32 i = 0; i < MAX_SET_PART_COUNT && data->m_nItemID[i]; i++)
    {
        if (itemid == data->m_nItemID[i])
        {
            set_item_count++;
            continue;
        }
        for (ConIt it = m_cons[CONSLOT_EQUIPPED].begin(); it != m_cons[CONSLOT_EQUIPPED].end(); ++it)
        {
            if (it->first != itemslot && it->second->m_pTemplate->m_nTemplateID == data->m_nItemID[i] && it->second->m_iteminfo.m_nCurDur > 0)
            {
                set_item_count++;
                break;
            }

        }
    }

    return set_item_count;
}

INT32 CItemBag::GetSetItemCountAfter(const SET_DATA* data)
{
    INT32 set_item_count = 0;

    for (INT32 i = 0; i < MAX_SET_PART_COUNT && data->m_nItemID[i]; i++)
    {
        for (ConIt it = m_cons[CONSLOT_EQUIPPED].begin(); it != m_cons[CONSLOT_EQUIPPED].end(); ++it)
        {
            if (it->second->m_pTemplate->m_nTemplateID == data->m_nItemID[i] && it->second->m_iteminfo.m_nCurDur > 0)
            {
                set_item_count++;
                break;
            }
        }
    }

    return set_item_count;
}

UINT8 _GetFxFromLevel(UINT16 l)
{
    if (l >= g_GWConfig.shRefineFxLevel2)
        return 2;
    if (l >= g_GWConfig.shRefineFxLevel1)
        return 1;
    return 0;
}

UINT8 CItemBag::GetRefineFx()
{
    Item* weapon = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    if (weapon)
        return cqyh::weapon_points::Total(weapon->m_iteminfo);
    else
        return 0;
}

INT32 CItemBag::GetPow()
{
    INT32 p = 0;
    std::map<const SET_DATA*, INT32> set_count;
    UINT16 equip_slot = 0;

    for (ConIt it = m_cons[CONSLOT_EQUIPPED].begin(); it != m_cons[CONSLOT_EQUIPPED].end(); it++)
    {
        Item* item = it->second;
        const EQUIP_DATA* equip_data = (const EQUIP_DATA*)item->m_pTemplate;

        //Equipment base combat power
        p += _GetPow(item);

        //Count set pieces; set attribute power is calculated later
        if (equip_data->m_SetData)
            set_count[equip_data->m_SetData]++;

        //Enhancement combat power
        equip_slot = it->first;
        LOG_PROCESS_ERROR(equip_slot < NES_EQUIPMENT_TOTAL);
        if (EquipmentRefineLevel(equip_slot))
        {
            const REFINE_ATTR_DATA* refine_attr_data = CDataManager<REFINE_ATTR_DATA>::GetInstance().GetData(
                REFINE_ATTR_DATA::MakeKey(EquipmentRefineLevel(equip_slot), m_pOwner->GetClass(), equip_slot));
            if (refine_attr_data)
            {
                for (UINT8 i = 0; i < MAX_REFINE_ATTR_COUNT; i++)
                {
                    if (refine_attr_data->m_nAttrID[i])
                    {
                        const ATTRIBUTE_DATA* attr_data = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(refine_attr_data->m_nAttrID[i]);
                        if (attr_data)
                        {
                            p += attr_data->m_nPow;
                        }
                    }
                }
            }
        }
    }

    //Calculate set combat power together
    for (std::map<const SET_DATA*, INT32>::iterator it = set_count.begin(); it != set_count.end(); it++)
    {
        const SET_DATA* set_data = it->first;
        for (UINT8 i = 0; i < MAX_SET_ATTR_COUNT; i++)
        {
            if (set_data->m_nCount[i] && it->second >= set_data->m_nCount[i] && set_data->m_pAttrData[i])
            {
                p += set_data->m_pAttrData[i]->m_nPow;
            }
        }
    }

Exit0:
    return p;
}

UINT8 CItemBag::SearchDefaultContainer(INT32 itemid, INT16 dur) const
{
    for (Container::const_iterator it = m_cons[CONSLOT_DEFAULT].begin(); it != m_cons[CONSLOT_DEFAULT].end(); ++it)
    {
        if (it->second->m_pTemplate->m_nTemplateID == itemid && it->second->m_iteminfo.m_nCurDur >= dur)
        {
            return it->first;
        }
    }
    return INVALID_ITEM_SLOT;
}

UINT8 CItemBag::SearchDefaultContainer(UINT8 itemtype, UINT8 itemsubtype, INT16 dur) const
{
    for (Container::const_iterator it = m_cons[CONSLOT_DEFAULT].begin(); it != m_cons[CONSLOT_DEFAULT].end(); ++it)
    {
        if (it->second->m_pTemplate->m_byType == itemtype &&
            it->second->m_pTemplate->m_bySubType == itemsubtype &&
            it->second->m_iteminfo.m_nCurDur >= dur)
        {
            return it->first;
        }
    }
    return INVALID_ITEM_SLOT;
}

BOOL CItemBag::LoseItemDur(INT32 itemid, INT16 dur, EItemLog reason)
{
    Item* item = NULL;
    Container::const_iterator it;

    LOG_PROCESS_ERROR(dur > 0);

    for (it = m_cons[CONSLOT_DEFAULT].begin(); it != m_cons[CONSLOT_DEFAULT].end(); ++it)
    {
        if (it->second->m_pTemplate->m_nTemplateID == itemid && it->second->m_iteminfo.m_nCurDur >= dur)
        {
            item = it->second;
            break;
        }
    }
    PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(
        item->m_pTemplate->m_byDurType == DURTYPE_STACK ||
        item->m_pTemplate->m_byDurType == DURTYPE_USE ||
        item->m_pTemplate->m_byDurType == DURTYPE_NONE);
    LOG_PROCESS_ERROR(item->m_iteminfo.m_nCurDur >= dur);

    _LoseDur(item, dur, reason);

    return TRUE;
Exit0:
    return FALSE;
}

BOOL CItemBag::LoseItemDur(UINT8 conslot, UINT8 itemslot, INT16 dur, EItemLog reason)
{
    Item* item = GetItem(conslot, itemslot);
    PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(dur > 0);

    LOG_PROCESS_ERROR(
        item->m_pTemplate->m_byDurType == DURTYPE_EQUIP ||
        item->m_pTemplate->m_byDurType == DURTYPE_STACK ||
        item->m_pTemplate->m_byDurType == DURTYPE_USE ||
        item->m_pTemplate->m_byDurType == DURTYPE_NONE);
    PROCESS_ERROR(item->m_iteminfo.m_nCurDur >= dur);

    _LoseDur(item, dur, reason);

    return TRUE;
Exit0:
    return FALSE;
}

BOOL CItemBag::LoseItemDur(UINT8 conslot, UINT8 itemslot, INT32 itemid, INT16 dur, EItemLog reason)
{
    Item* item = GetItem(conslot, itemslot);
    PROCESS_ERROR(item);
    PROCESS_ERROR(item->m_iteminfo.m_nTemplateID == itemid);
    LOG_PROCESS_ERROR(dur > 0);

    LOG_PROCESS_ERROR(
        item->m_pTemplate->m_byDurType == DURTYPE_EQUIP ||
        item->m_pTemplate->m_byDurType == DURTYPE_STACK ||
        item->m_pTemplate->m_byDurType == DURTYPE_USE ||
        item->m_pTemplate->m_byDurType == DURTYPE_NONE);
    PROCESS_ERROR(item->m_iteminfo.m_nCurDur > 0);

    _LoseDur(item, dur, reason);

    return TRUE;
Exit0:
    return FALSE;
}

void CItemBag::UpdateBlackMarketLimit()
{
    UINT32 cur_time = CGameWorld::GetInstance().GetGameTime();

    for (std::map<INT32, BMRoleLimitInfo>::iterator it = m_black_market_limit_map.begin(); it != m_black_market_limit_map.end();)
    {
        if (it->second.dwNextRefreshTime <= cur_time)
            m_black_market_limit_map.erase(it++);
        else
            ++it;
    }
}

INT32 CItemBag::DecreaseBlackMarketLimit(const BLACK_MARKET_DATA* data)
{
    std::map<INT32, BMRoleLimitInfo>::iterator it;
    LOG_PROCESS_ERROR(data);
    LOG_PROCESS_ERROR(data->nLimitType == ebmltRole);
    LOG_PROCESS_ERROR(data->nLimit > 0);

    it = m_black_market_limit_map.find(data->nBMProductID);
    if (it == m_black_market_limit_map.end())
    {
        m_black_market_limit_map[data->nBMProductID].nCount = data->nLimit - 1;
        m_black_market_limit_map[data->nBMProductID].dwNextRefreshTime = CGameWorld::GetInstance().GetGameTime() + data->dwRefreshTime;
    }
    else
    {
        LOG_PROCESS_ERROR(m_black_market_limit_map[data->nBMProductID].nCount > 0);
        m_black_market_limit_map[data->nBMProductID].nCount--;
    }

    return m_black_market_limit_map[data->nBMProductID].nCount;

Exit0:
    return 0;
}

void CItemBag::UpdateBlackMarketCooldown()
{
    UINT32 cur_time = CGameWorld::GetInstance().GetGameTime();

    for (std::map<INT32, UINT32>::iterator it = m_black_market_cooldown_map.begin(); it != m_black_market_cooldown_map.end();)
    {
        if (it->second <= cur_time)
            m_black_market_cooldown_map.erase(it++);
        else
            ++it;
    }
}

INT32 CItemBag::OnBlackMarketBuy(INT32 productid)
{
    INT32 nResult = errItemUnknown;
    INT32 interact_result = errItemUnknown;
    BOOL bRet = FALSE;
    INT32 res;
    const BLACK_MARKET_DATA* data = NULL;
    const ITEM_DATA* item_data = NULL;
    CNpc* npc = NULL;
    INT32 left_count = 0;

    LOG_PROCESS_ERROR(productid);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->IsDead(), errItemRoleDead);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);

    data = CDataManager<BLACK_MARKET_DATA>::GetInstance().GetData(productid);
    LOG_PROCESS_ERROR(data);

    item_data = GetItemData(data->nItemID);
    LOG_PROCESS_ERROR(item_data);

    npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

    interact_result = m_pOwner->CanInteract(npc);
    PROCESS_ERROR_RET_CODE(interact_result == errSuccess, interact_result);

    PROCESS_ERROR_RET_CODE(data->nBMID == npc->GetNpcData()->nBlackMarketID, errItemBlackMarketNotFound);

    PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);
    PROCESS_ERROR_RET_CODE(_GetBagWeight() + item_data->m_nWeight <= m_pOwner->GetAttr(catBagWeightLmt), errItemBagTooHeavy);
    PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= data->nPrice, errItemNotEnoughMoneytype02);

    if (data->dwCooldownTime)
    {
        UpdateBlackMarketCooldown();
        PROCESS_ERROR_RET_CODE(m_black_market_cooldown_map.find(productid) == m_black_market_cooldown_map.end(), errItemBlackMarketCooldown);
    }

    if (data->nLimitType == ebmltServer)
    {
#ifndef _ROBOT
        bRet = CCliMessageHandler::GetInstance().DoMSCheckBlackMarketProduct(m_pOwner->GetObjID(), productid);
        LOG_PROCESS_ERROR(bRet);
#endif // _ROBOT
        return errSuccess;
    }
    else if (data->nLimitType == ebmltRole)
    {
        UpdateBlackMarketLimit();
        std::map<INT32, BMRoleLimitInfo>::iterator it = m_black_market_limit_map.find(productid);
        PROCESS_ERROR_RET_CODE(it == m_black_market_limit_map.end() || it->second.nCount > 0, errItemBlackMarketSold);
    }

    if (data->dwCooldownTime)
    {
        m_black_market_cooldown_map[productid] = CGameWorld::GetInstance().GetGameTime() + data->dwCooldownTime;
    }

    if (data->nLimitType == ebmltRole)
    {
        left_count = DecreaseBlackMarketLimit(data);
    }

    res = SubMoney(MONEYTYPE_02, data->nPrice, MONEYLOG_BLACK_MARKET, 0);
    LOG_PROCESS_ERROR_RET_CODE(res == errSuccess, res);

    res = AddItem(data->nItemID, 1, ITEMLOG_BLACK_MARKET, 0, FALSE);
    LOG_PROCESS_ERROR_RET_CODE(res == errSuccess, res);

#ifndef _ROBOT
    CCliMessageHandler::GetInstance().DoBlackMarketBuy(m_pOwner, productid, left_count);
#endif

    return errSuccess;

Exit0:
    return nResult;
}

INT32 CItemBag::OnMsBlackMarketBuy(INT32 productid, INT32 count)
{
    INT32 nResult = errItemUnknown;
    INT32 interact_result = errItemUnknown;
    INT32 res;
    const BLACK_MARKET_DATA* data = NULL;
    const ITEM_DATA* item_data = NULL;
    CNpc* npc = NULL;

    LOG_PROCESS_ERROR(productid);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->IsDead(), errItemRoleDead);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);

    data = CDataManager<BLACK_MARKET_DATA>::GetInstance().GetData(productid);
    LOG_PROCESS_ERROR(data);
    LOG_PROCESS_ERROR(data->nLimitType == ebmltServer);

    item_data = GetItemData(data->nItemID);
    LOG_PROCESS_ERROR(item_data);

    npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

    interact_result = m_pOwner->CanInteract(npc);
    PROCESS_ERROR_RET_CODE(interact_result == errSuccess, interact_result);

    PROCESS_ERROR_RET_CODE(data->nBMID == npc->GetNpcData()->nBlackMarketID, errItemBlackMarketNotFound);

    PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);
    PROCESS_ERROR_RET_CODE(_GetBagWeight() + item_data->m_nWeight <= m_pOwner->GetAttr(catBagWeightLmt), errItemBagTooHeavy);
    PROCESS_ERROR_RET_CODE(GetMoney(MONEYTYPE_02) >= data->nPrice, errItemNotEnoughMoneytype02);

    if (data->dwCooldownTime)
    {
        m_black_market_cooldown_map[productid] = CGameWorld::GetInstance().GetGameTime() + data->dwCooldownTime;
    }

    res = SubMoney(MONEYTYPE_02, data->nPrice, MONEYLOG_BLACK_MARKET, 0);
    LOG_PROCESS_ERROR_RET_CODE(res == errSuccess, res);

    res = AddItem(data->nItemID, 1, ITEMLOG_BLACK_MARKET, 0, FALSE);
    LOG_PROCESS_ERROR_RET_CODE(res == errSuccess, res);

#ifndef _ROBOT
    CCliMessageHandler::GetInstance().DoBlackMarketBuy(m_pOwner, productid, count);
#endif

    return errSuccess;

Exit0:
    return nResult;
}

// Probably deprecated
INT32 CItemBag::Gamble(UINT8 equiptype)
{
    INT32 nResult = errItemUnknown;
    const GAMBLE_DATA* data = NULL;
    CNpc* npc = NULL;
    DropContent content;
    const DROP_GROUP_DATA* drop_group_data = NULL;
    BOOL bRet;

    LOG_PROCESS_ERROR(equiptype != ITEMSUBTYPE_INVALID);

    data = CDataManager<GAMBLE_DATA>::GetInstance().GetData(equiptype);
    LOG_PROCESS_ERROR(data);

    npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

    nResult = m_pOwner->CanInteract(npc);
    PROCESS_ERROR(nResult == errSuccess);

    LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractGamble, errNpcNoSuchFunction);

    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->IsDead(), errItemRoleDead);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);
    PROCESS_ERROR_RET_CODE(GetItemCount(data->nCostItemID) >= data->nCostItemCount, errItemNotEnough);

    //drop_group_data = CDropManager::GetInstance().GetData(data->nDropGroupID);
    drop_group_data = CDropManager::GetInstance().GetData(data->NormalDrop.nDropGroupID);
    LOG_PROCESS_ERROR(drop_group_data);

    DeleteItemId(data->nCostItemID, data->nCostItemCount, ITEMLOG_GAMBLE, FALSE, 0);

#ifndef _ROBOT
    //if (g_Random(RATE_MAX) < data->nSuccessRate)
    if (g_Random(RATE_MAX) < data->NormalDrop.nDropChance)
    {
        CCliMessageHandler::GetInstance().DoGamble(m_pOwner, 0, 0);
        return errSuccess;
    }
#endif

    bRet = CDropGenerator::GetInstance().GenerateDropContentFromDropGroupData(m_pOwner->GetServerGroup(), drop_group_data, content);
    if (bRet)
    {
        LOG_PROCESS_ERROR(content.m_type == DropContent::DROP_ITEM);
        LOG_PROCESS_ERROR(content.m_item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);
        LOG_PROCESS_ERROR(content.m_item->m_pTemplate->m_bySubType == equiptype);

        CItemMgr::GetInstance().GenerateRandomAttributes(content.m_item, data->nRandomAttrFactor);
        //CItemMgr::GetInstance().GenerateRandomSockets(content.m_item, data->nSocketFactor);

        INT32 itemid = content.m_item->m_iteminfo.m_nTemplateID;
        INT32 nRetCode = AddItem(content.m_item, ITEMLOG_GAMBLE, 0);

        LOG_PROCESS_ERROR(nRetCode == errSuccess);

#ifndef _ROBOT
        CCliMessageHandler::GetInstance().DoGamble(m_pOwner, 1, itemid);
#endif
    }
    else
    {
#ifndef _ROBOT
        CCliMessageHandler::GetInstance().DoGamble(m_pOwner, 0, 0);
#endif
    }

    return errSuccess;

Exit0:
    return nResult;
}

// Equipment reforging
INT32 CItemBag::GambleAdvance(INT32 nGambleType, INT32 nGambleLevel)
{
    INT32 nResult = errItemUnknown;

    const GAMBLE_DATA* data = NULL;
    CNpc* npc = NULL;
    DropContent content;
    const DROP_GROUP_DATA* drop_group_data = NULL;
    BOOL bRet;

    INT32 tmpGambleType = ITEMSUBTYPE_INVALID;
    switch (nGambleType)
    {
    case egtEquipWeapon:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_WEAPON;
        break;
    }
    case egtEquipHat:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_HAT;
        break;
    }
    case egtEquipShoulderArmor:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_SHOULDER_ARMOR;
        break;
    }
    case egtEquipChestArmor:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_CHEST_ARMOR;
        break;
    }
    case egtEquipWristArmor:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_WRIST_ARMOR;
        break;
    }
    case egtEquipBelt:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_BELT;
        break;
    }
    case egtEquipShoes:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_SHOES;
        break;
    }
    case egtEquipCloak:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_CLOAK;
        break;
    }
    case egtEquipNecklace:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_NECKLACE;
        break;
    }
    case egtEquipRing:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_RING;
        break;
    }
    case egtEquipBracelet:
    {
        tmpGambleType = ITEMSUBTYPE_EQUIP_BRACELET;
        break;
    }
    case egtInvalid:
    {
        tmpGambleType = ITEMSUBTYPE_INVALID;
        break;
    }
    default:
    {
        tmpGambleType = ITEMSUBTYPE_INVALID;
        break;
    }
    }

    LOG_PROCESS_ERROR(tmpGambleType != ITEMSUBTYPE_INVALID);

    data = CDataManager<GAMBLE_DATA>::GetInstance().GetData(nGambleType << 16 | nGambleLevel);
    if (!data) {
        m_pOwner->Say(m_pOwner->GetObjID(), cltTvShow, reinterpret_cast<const char*>(u8"该重铸配方暂未开放，材料未扣除。"));
        return errItemCannotUse;
    }

    npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

    nResult = m_pOwner->CanInteract(npc);
    PROCESS_ERROR(nResult == errSuccess);

    LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractGamble, errNpcNoSuchFunction);

    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->IsDead(), errItemRoleDead);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);
    PROCESS_ERROR_RET_CODE(GetItemCount(data->nCostItemID) >= data->nCostItemCount, errItemNotEnough);

    drop_group_data = CDropManager::GetInstance().GetData(data->NormalDrop.nDropGroupID);
    if (!drop_group_data) {
        m_pOwner->Say(m_pOwner->GetObjID(), cltTvShow, reinterpret_cast<const char*>(u8"该重铸配方暂未开放，材料未扣除。"));
        return errItemCannotUse;
    }

    nResult = DeleteItemId(data->nCostItemID, data->nCostItemCount, ITEMLOG_GAMBLE, FALSE, 0);
    PROCESS_ERROR(nResult == errSuccess);

#ifndef _ROBOT
    //if (g_Random(RATE_MAX) < data->NormalDrop.nDropChance)
    if (g_Random(RATE_MAX * 100) >= data->NormalDrop.nDropChance)
    {
        CCliMessageHandler::GetInstance().DoGamble(m_pOwner, 0, 0);
        return errSuccess;
    }
#endif

    bRet = CDropGenerator::GetInstance().GenerateDropContentFromDropGroupData(m_pOwner->GetServerGroup(), drop_group_data, content);
    if (bRet)
    {
        LOG_PROCESS_ERROR(content.m_type == DropContent::DROP_ITEM);
        LOG_PROCESS_ERROR(content.m_item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);
        LOG_PROCESS_ERROR(content.m_item->m_pTemplate->m_bySubType == tmpGambleType);

        CItemMgr::GetInstance().GenerateRandomAttributes(content.m_item, data->nRandomAttrFactor);
        //CItemMgr::GetInstance().GenerateRandomSockets(content.m_item, data->nSocketFactor);

        INT32 itemid = content.m_item->m_iteminfo.m_nTemplateID;
        INT32 nRetCode = AddItem(content.m_item, ITEMLOG_GAMBLE, 0);

        LOG_PROCESS_ERROR(nRetCode == errSuccess);

#ifndef _ROBOT
        CCliMessageHandler::GetInstance().DoGamble(m_pOwner, 1, itemid);
#endif
    }
    else
    {
#ifndef _ROBOT
        CCliMessageHandler::GetInstance().DoGamble(m_pOwner, 0, 0);
#endif
    }

    return errSuccess;

Exit0:
    return nResult;
}

// Spellbook reforging
INT32 CItemBag::SpellBookGamble()
{
    INT32 nResult = errItemUnknown;

    const GAMBLE_DATA* data = NULL;
    CNpc* npc = NULL;
    DropContent content;
    const DROP_GROUP_DATA* drop_group_data = NULL;
    BOOL bRet;

    data = CDataManager<GAMBLE_DATA>::GetInstance().GetData(egtSpellBook << 16 | 0);
    LOG_PROCESS_ERROR(data);

    npc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    PROCESS_ERROR_RET_CODE(npc, errNpcNotFound);

    nResult = m_pOwner->CanInteract(npc);
    PROCESS_ERROR(nResult == errSuccess);

    LOG_PROCESS_ERROR_RET_CODE(npc->GetNpcData()->bInteractSpellBookGamble, errNpcNoSuchFunction);

    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->IsDead(), errItemRoleDead);
    LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMoveState() != CMS_STALL, errItemStall);
    LOG_PROCESS_ERROR_RET_CODE(!m_pOwner->GetTrade()->IsTrading(), errItemTrading);
    PROCESS_ERROR_RET_CODE(GetFreeSlots(CONSLOT_DEFAULT) > 0, errItemBagFull);
    PROCESS_ERROR_RET_CODE(GetItemCount(data->nCostItemID) >= data->nCostItemCount, errItemNotEnough);

    drop_group_data = CDropManager::GetInstance().GetData(data->NormalDrop.nDropGroupID);
    LOG_PROCESS_ERROR(drop_group_data);

    DeleteItemId(data->nCostItemID, data->nCostItemCount, ITEMLOG_SPELL_BOOK_GAMBLE, FALSE, 0);

#ifndef _ROBOT
    if (g_Random(RATE_MAX * 100) < data->NormalDrop.nDropChance)
    {
        CCliMessageHandler::GetInstance().DoSpellBookGamble(m_pOwner, 0, 0);
        return errSuccess;
    }
#endif

    bRet = CDropGenerator::GetInstance().GenerateDropContentFromDropGroupData(m_pOwner->GetServerGroup(), drop_group_data, content);
    if (bRet)
    {
        LOG_PROCESS_ERROR(content.m_type == DropContent::DROP_ITEM);
        LOG_PROCESS_ERROR(content.m_item->m_pTemplate->m_byType == ITEMTYPE_SPELLBOOK);
        LOG_PROCESS_ERROR(content.m_item->m_pTemplate->m_bySubType == ITEMSUBTYPE_SPELLBOOK_PLAYER);

        INT32 itemid = content.m_item->m_iteminfo.m_nTemplateID;
        INT32 nRetCode = AddItem(content.m_item, ITEMLOG_SPELL_BOOK_GAMBLE, 0);

        LOG_PROCESS_ERROR(nRetCode == errSuccess);

#ifndef _ROBOT
        CCliMessageHandler::GetInstance().DoSpellBookGamble(m_pOwner, 1, itemid);
#endif
    }
    else
    {
#ifndef _ROBOT
        CCliMessageHandler::GetInstance().DoSpellBookGamble(m_pOwner, 0, 0);
#endif
    }

    return errSuccess;

Exit0:
    return nResult;
}

BOOL CItemBag::CheckTemplateIDIsTimeCard(INT32 nTemplateID)
{
    for (auto id : g_ServerConfig.CC.nCustomGameTimeCardTemplateID)
    {
        if (id == nTemplateID)
        {
            return TRUE;
        }
    }
    return FALSE;
}

//////////////////////////////////////////////////////////////////////////
//private:

INT32 CItemBag::AddItemToContainer(Item* item, UINT8 conslot, EItemLog reason, UINT64 userdefine)
{
    INT32 nResult = errItemUnknown;
    BOOL delete_item = FALSE;
    Container& container = m_cons[conslot];

    if (conslot == CONSLOT_DEFAULT &&
        (reason == ITEMLOG_LOOT || reason == ITEMLOG_SHOP || reason == ITEMLOG_BUY_BACK))
    {
        if (_GetBagWeight() + item->GetWeight() > m_pOwner->GetAttr(catBagWeightLmt))
            return errItemBagTooHeavy;
    }

    if (item->m_pTemplate->m_byDurType == DURTYPE_STACK)
    {
        //If stackable, try to stack the item with an identical item
        for (ConIt it = container.begin(); it != container.end(); ++it)
        {
            Item* olditem = it->second;
            if (olditem->m_pTemplate == item->m_pTemplate &&
                (olditem->m_iteminfo.m_byBindType == item->m_iteminfo.m_byBindType ||
                    olditem->m_iteminfo.m_byBindType == BINDTYPE_BINDED && item->m_iteminfo.m_byBindType == BINDTYPE_BOP) &&
                olditem->m_iteminfo.m_nCurDur + item->m_iteminfo.m_nCurDur <= item->m_pTemplate->m_nDur)
            {
                olditem->m_iteminfo.m_nCurDur += item->m_iteminfo.m_nCurDur;

#ifndef _ROBOT
                if (!m_pOwner->IsLoading())
                {
                    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, olditem);
                }

                if (olditem->m_pTemplate->m_byLog)
                {
                    CCliMessageHandler::GetInstance().DoDLLogItem(
                        m_pOwner->GetObjID(),
                        m_pOwner->GetServerGroup(),
                        olditem->m_iteminfo.m_llGuid,
                        olditem->m_pTemplate->m_nTemplateID,
                        item->m_iteminfo.m_nCurDur,
                        reason,
                        ITEMACTION_INC,
                        userdefine);
                }

                if (olditem->m_pTemplate->m_byStat)
                {
                    CCliMessageHandler::GetInstance().DoDLStatItem(
                        m_pOwner->GetServerGroup(),
                        olditem->m_pTemplate->m_nTemplateID,
                        item->m_iteminfo.m_nCurDur,
                        1);
                }
#endif // _ROBOT

                delete_item = TRUE;
                nResult = errSuccess;
                break;
            }
        }
    }

    if (nResult != errSuccess)
    {
        //If not stackable, find an empty slot
        UINT8 itemslot = 0;
        BOOL found = FALSE;
        for (ConIt it = container.begin(); it != container.end(); ++it)
        {
            if (itemslot < it->first)
            {
                found = TRUE;
                break;
            }
            itemslot++;
        }

        if (found || itemslot < m_con_sizes[conslot])
        {
            container.insert(Container::value_type(itemslot, item));
            item->SetPos(conslot, itemslot);

            // Bind on pickup
            if (item->m_iteminfo.m_byBindType == BINDTYPE_BOP)
                item->m_iteminfo.m_byBindType = BINDTYPE_BINDED;

            // Bind on trade
            if (item->m_iteminfo.m_byBindType == BINDTYPE_BOT && reason == ITEMLOG_PLAYER_TRADE)
                item->m_iteminfo.m_byBindType = BINDTYPE_BINDED;

#ifndef _ROBOT
            if (!m_pOwner->IsLoading())
            {
                CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);
            }

            if (item->m_pTemplate->m_byLog)
            {
                CCliMessageHandler::GetInstance().DoDLLogItem(
                    m_pOwner->GetObjID(),
                    m_pOwner->GetServerGroup(),
                    item->m_iteminfo.m_llGuid,
                    item->m_pTemplate->m_nTemplateID,
                    item->m_pTemplate->m_byDurType == DURTYPE_STACK ? item->m_iteminfo.m_nCurDur : 1,
                    reason,
                    ITEMACTION_ADD,
                    userdefine);

                if (item->m_pTemplate->m_byType == ITEMTYPE_EQUIP)
                {
                    CCliMessageHandler::GetInstance().DoDLChangeItem(
                        m_pOwner->GetServerGroup(),
                        m_pOwner->GetObjID(),
                        reason,
                        item->m_iteminfo);
                }
            }

            if (item->m_pTemplate->m_byStat)
            {
                CCliMessageHandler::GetInstance().DoDLStatItem(
                    m_pOwner->GetServerGroup(),
                    item->m_pTemplate->m_nTemplateID,
                    item->m_pTemplate->m_byDurType == DURTYPE_STACK ? item->m_iteminfo.m_nCurDur : 1,
                    1);
            }
#endif // _ROBOT
            nResult = errSuccess;
        }
        else
            nResult = errItemBagFull;
    }

#ifndef _ROBOT
    if (nResult == errSuccess)
    {
        CheckWeight();
        if (reason == ITEMLOG_LOOT)
        {
            CTeamInGS* pTeam = CGameWorld::GetInstance().FindTeam(m_pOwner->GetTeamID());
            if (pTeam)
            {
                for (UINT32 i = 0; i < pTeam->GetMaxMemberCount(); i++)
                {
                    CRole* teammate = CGameWorld::GetInstance().FindValidRole(pTeam->GetMemberTable(i).dwRoleID);
                    if (teammate)
                        CCliMessageHandler::GetInstance().DoPickUpItem(teammate, m_pOwner->GetObjID(), item);
                }
            }
            else
                CCliMessageHandler::GetInstance().DoPickUpItem(m_pOwner, m_pOwner->GetObjID(), item);
        }

        if (item->m_pTemplate->m_nHandbookType > htInvalid)
        {
            if (item->m_pTemplate->m_nHandbookType >= htEquip_Begin && item->m_pTemplate->m_nHandbookType < htEquip_End)
            {
                if (item->m_pTemplate->m_byType == ITEMTYPE_EQUIP)
                {
                    EQUIP_DATA* equip = (EQUIP_DATA*)item->m_pTemplate;
                    if (equip->m_SetData != NULL)
                    {
                        BOOL bSetComplete = TRUE;
                        for (INT32 i = 0; i < MAX_SET_PART_COUNT; i++)
                        {
                            if (equip->m_SetData->m_nItemID[i] != 0)
                            {
                                INT32 nCount = GetItemCount(equip->m_SetData->m_nItemID[i], FALSE);
                                if (nCount <= 0)
                                {
                                    bSetComplete = FALSE;
                                    break;
                                }
                            }
                        }
                        if (bSetComplete)
                        {
                            m_pOwner->GetAchievementList().ActivateHandbook(equip->m_SetData->m_nHandbookType, equip->m_SetData->m_nHankbookIndex);
                        }
                    }
                }
            }
            m_pOwner->GetAchievementList().ActivateHandbook(item->m_pTemplate->m_nHandbookType, item->m_pTemplate->m_nHandbookIndex);
        }
    }
#endif // _ROBOT

    if (delete_item)
    {
        BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(item);
        LOG_CHECK_ERROR(bItemRet);
    }

    return nResult;
}


BOOL CItemBag::_CheckValidItemPos(UINT8 conslot, UINT8 itemslot)
{
    return (conslot < CONSLOT_COUNT && itemslot < m_con_sizes[conslot]);
}

BOOL CItemBag::_SrcDstSame(UINT8 srcconslot, UINT8 srcitemslot, UINT8 dstconslot, UINT8 dstitemslot)
{
    return (srcconslot == dstconslot && srcitemslot == dstitemslot);
}

BOOL CItemBag::_Satisfied(CCharacter* poChar, const Item* item) const
{
    PROCESS_ERROR(poChar);

    if (poChar->GetLevel() < item->m_pTemplate->m_byRequireLevel)
        return FALSE;

    if (item->m_pTemplate->m_byRequireGender != cstInvalid)
    {
        if (item->m_pTemplate->m_byRequireGender != poChar->GetSex())
            return FALSE;
    }

    if ((item->m_pTemplate->m_byRequireClass & (1 << poChar->GetClass())) == 0)
        return FALSE;

    if (item->m_pTemplate->m_byType == ITEMTYPE_EQUIP)
    {
        const EQUIP_DATA* equip_data = (const EQUIP_DATA*)item->m_pTemplate;
        if (poChar->GetAttr(catMaxPhyAtk) < (poChar->GetObjType()==otRole?cqyh::dragon::EquipmentRequirement(static_cast<CRole*>(poChar),equip_data->m_nRequireMaxPhyAtk):equip_data->m_nRequireMaxPhyAtk))
            return FALSE;
        if (poChar->GetAttr(catMaxMagAtk) < (poChar->GetObjType()==otRole?cqyh::dragon::EquipmentRequirement(static_cast<CRole*>(poChar),equip_data->m_nRequireMaxMagAtk):equip_data->m_nRequireMaxMagAtk))
            return FALSE;
        if (poChar->GetAttr(catMaxTaoAtk) < (poChar->GetObjType()==otRole?cqyh::dragon::EquipmentRequirement(static_cast<CRole*>(poChar),equip_data->m_nRequireMaxTaoAtk):equip_data->m_nRequireMaxTaoAtk))
            return FALSE;
        if (poChar->GetAttr(catMaxStabAtk) < (poChar->GetObjType()==otRole?cqyh::dragon::EquipmentRequirement(static_cast<CRole*>(poChar),equip_data->m_nRequireMaxStabAtk):equip_data->m_nRequireMaxStabAtk))
            return FALSE;
        if (poChar->GetAttr(catMaxArcheryAtk) < (poChar->GetObjType()==otRole?cqyh::dragon::EquipmentRequirement(static_cast<CRole*>(poChar),equip_data->m_nRequireMaxArcheryAtk):equip_data->m_nRequireMaxArcheryAtk))
            return FALSE;
    }

    return TRUE;
Exit0:
    return FALSE;
}

BOOL CItemBag::_CorrectSlot(const Item* item, UINT8 itemslot)
{
    LOG_PROCESS_ERROR(item && item->m_pTemplate);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);

    switch (item->m_pTemplate->m_bySubType)
    {
    case ITEMSUBTYPE_EQUIP_WEAPON:
        return itemslot == NES_MAIN_HAND;
    case ITEMSUBTYPE_EQUIP_HAT:
        return itemslot == NES_HEAD;
    case ITEMSUBTYPE_EQUIP_SHOULDER_ARMOR:
        return itemslot == NES_SHOULDER;
    case ITEMSUBTYPE_EQUIP_CHEST_ARMOR:
        return itemslot == NES_BODY;
    case ITEMSUBTYPE_EQUIP_WRIST_ARMOR:
        return itemslot == NES_ARM;
    case ITEMSUBTYPE_EQUIP_BELT:
        return itemslot == NES_WAIST;
    case ITEMSUBTYPE_EQUIP_SHOES:
        return itemslot == NES_FOOT;
    case ITEMSUBTYPE_EQUIP_CLOAK:
        return itemslot == NES_BACK;
    case ITEMSUBTYPE_EQUIP_NECKLACE:
        return itemslot == NES_NECK;
    case ITEMSUBTYPE_EQUIP_RING:
        return itemslot == NES_FINGER_L || itemslot == NES_FINGER_R;
    case ITEMSUBTYPE_EQUIP_BRACELET:
        return itemslot == NES_WRIST_L || itemslot == NES_WRIST_R;
    case ITEMSUBTYPE_EQUIP_HONOR:
        return itemslot == NES_HONOR;
    case ITEMSUBTYPE_EQUIP_JADE:
        return itemslot == NES_JADE;
    case ITEMSUBTYPE_EQUIP_OFFHAND:
        return itemslot == NES_WARGEAR;
    default:
        return FALSE;
    }

Exit0:
    return FALSE;
}

BOOL CItemBag::_CorrectDepositSlot(const Item* item, UINT8 itemslot)
{
    LOG_PROCESS_ERROR(item && item->m_pTemplate);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == ITEMTYPE_DEPOSIT);

    switch (item->m_pTemplate->m_bySubType)
    {
    case ITEMSUBTYPE_DEPOSIT_SOUL:
        return itemslot == DEPOSIT_SOUL_SLOT;
    case ITEMSUBTYPE_DEPOSIT_EXP:
        return itemslot == DEPOSIT_EXP_SLOT;
    default:
        return FALSE;
    }

Exit0:
    return FALSE;
}

INT32 CItemBag::_MoveItem(UINT8 srcconslot, UINT8 srcitemslot, UINT8 dstconslot, UINT8 dstitemslot)
{
    // The WS capacity update does not allocate an object for every slot.
    // A position-only swap can read beyond a sparse array, then store the
    // unrelated value in the source slot. Publish committed records instead.
    const bool crossBag = srcconslot != dstconslot && IsGeneralBag(srcconslot) && IsGeneralBag(dstconslot);
    const bool destinationStorage = IsGeneralBag(dstconslot) || dstconslot == CONSLOT_BANK ||
        dstconslot == CONSLOT_HERO_EQUIPMENT || dstconslot == CONSLOT_DEPOSIT;
    // Native equipment handling addresses the ordinary bag, not the resource bag.
    const bool resourceEquip = srcconslot == CONSLOT_RESOURCE &&
        (dstconslot == CONSLOT_EQUIPPED || dstconslot == CONSLOT_HERO_EQUIPPED);
    bool publishSnapshot = resourceEquip;
    bool exchanged = false;
    ConIt srcit = m_cons[srcconslot].find(srcitemslot);
    if (srcit == m_cons[srcconslot].end())
        return errItemNotFound;
    Item* srcitem = srcit->second;

    ConIt dstit = m_cons[dstconslot].find(dstitemslot);
    Item* dstitem = NULL;
    if (dstit == m_cons[dstconslot].end())
    {
        //Move item to an empty slot
#ifndef _ROBOT
        publishSnapshot = publishSnapshot || (destinationStorage && !crossBag);
        if (!crossBag && !publishSnapshot)
            CCliMessageHandler::GetInstance().DoSendItemSwap(m_pOwner, srcconslot, srcitemslot, dstconslot, dstitemslot);
#endif // _ROBOT
        m_cons[srcconslot].erase(srcit);
        m_cons[dstconslot][dstitemslot] = srcitem;
        srcitem->SetPos(dstconslot, dstitemslot);
    }
    else
    {
        //Move item onto another item
        dstitem = dstit->second;
        if (srcitem->m_pTemplate->m_byDurType == DURTYPE_STACK &&
            srcitem->m_pTemplate->m_nDur > 1 &&
            dstitem->m_iteminfo.m_nCurDur < srcitem->m_pTemplate->m_nDur &&
            srcitem->m_pTemplate == dstitem->m_pTemplate &&
            srcitem->m_iteminfo.m_byBindType == dstitem->m_iteminfo.m_byBindType)
        {
            //Stack
            if (srcitem->m_iteminfo.m_nCurDur + dstitem->m_iteminfo.m_nCurDur <= srcitem->m_pTemplate->m_nDur)
            {
                dstitem->m_iteminfo.m_nCurDur += srcitem->m_iteminfo.m_nCurDur;
#ifndef _ROBOT
                if (!crossBag)
                    CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner, srcconslot, srcitemslot);
                if (!crossBag)
                    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, dstitem);

                if (srcitem->m_pTemplate->m_byLog)
                {
                    CCliMessageHandler::GetInstance().DoDLLogItem(
                        m_pOwner->GetObjID(),
                        m_pOwner->GetServerGroup(),
                        srcitem->m_iteminfo.m_llGuid,
                        srcitem->m_pTemplate->m_nTemplateID,
                        srcitem->m_iteminfo.m_nCurDur,
                        ITEMLOG_MOVE,
                        ITEMACTION_DEL,
                        dstitem->m_iteminfo.m_llGuid);

                    CCliMessageHandler::GetInstance().DoDLLogItem(
                        m_pOwner->GetObjID(),
                        m_pOwner->GetServerGroup(),
                        dstitem->m_iteminfo.m_llGuid,
                        dstitem->m_pTemplate->m_nTemplateID,
                        srcitem->m_iteminfo.m_nCurDur,
                        ITEMLOG_MOVE,
                        ITEMACTION_INC,
                        srcitem->m_iteminfo.m_llGuid);
                }

#endif // _ROBOT
                BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(srcitem);
                LOG_CHECK_ERROR(bItemRet);
                m_cons[srcconslot].erase(srcit);
            }
            else
            {
                INT32 real_count = dstitem->m_pTemplate->m_nDur - dstitem->m_iteminfo.m_nCurDur;

                srcitem->m_iteminfo.m_nCurDur -= real_count;
                dstitem->m_iteminfo.m_nCurDur += real_count;

#ifndef _ROBOT
                if (!crossBag)
                    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, srcitem);
                if (!crossBag)
                    CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, dstitem);

                if (srcitem->m_pTemplate->m_byLog)
                {
                    CCliMessageHandler::GetInstance().DoDLLogItem(
                        m_pOwner->GetObjID(),
                        m_pOwner->GetServerGroup(),
                        srcitem->m_iteminfo.m_llGuid,
                        srcitem->m_pTemplate->m_nTemplateID,
                        real_count,
                        ITEMLOG_MOVE,
                        ITEMACTION_DEC,
                        dstitem->m_iteminfo.m_llGuid);

                    CCliMessageHandler::GetInstance().DoDLLogItem(
                        m_pOwner->GetObjID(),
                        m_pOwner->GetServerGroup(),
                        dstitem->m_iteminfo.m_llGuid,
                        dstitem->m_pTemplate->m_nTemplateID,
                        real_count,
                        ITEMLOG_MOVE,
                        ITEMACTION_INC,
                        srcitem->m_iteminfo.m_llGuid);
                }
#endif // _ROBOT
            }
        }
        else
        {
            //Swap
            exchanged = true;
#ifndef _ROBOT
            publishSnapshot = publishSnapshot || (destinationStorage && !crossBag);
            if (!crossBag && !publishSnapshot)
                CCliMessageHandler::GetInstance().DoSendItemSwap(m_pOwner, srcconslot, srcitemslot, dstconslot, dstitemslot);
#endif // _ROBOT
            m_cons[srcconslot][srcitemslot] = dstitem;
            dstitem->SetPos(srcconslot, srcitemslot);
            m_cons[dstconslot][dstitemslot] = srcitem;
            srcitem->SetPos(dstconslot, dstitemslot);
        }
    }

#ifndef _ROBOT
    if (crossBag)
    {
        // Bag <-> resource is not an equip operation. A full snapshot clears
        // worn gear and rebuilds the actor. Publish only the two committed
        // slots, never a position-only swap into a potentially sparse array.
        auto& client = CCliMessageHandler::GetInstance();
        Item* const from = GetItem(srcconslot, srcitemslot);
        Item* const to = GetItem(dstconslot, dstitemslot);
        // Full merges destroy srcitem. Do not inspect the old object.
        // Exchanges must invalidate both identities before either is reused.
        bool ok = to != nullptr;
        if (ok && (!from || exchanged))
            ok = client.DoSendItemDelete(m_pOwner, srcconslot, srcitemslot) != FALSE;
        if (ok && exchanged)
            ok = client.DoSendItemDelete(m_pOwner, dstconslot, dstitemslot) != FALSE;
        if (ok && from)
            ok = client.DoSendItemChange(m_pOwner, from) != FALSE;
        if (ok)
            ok = client.DoSendItemChange(m_pOwner, to) != FALSE;
        if (!ok)
            LOG_CHECK_ERROR(client.DoSyncItemBag(m_pOwner));
    }
    else if (publishSnapshot)
    {
        auto& client = CCliMessageHandler::GetInstance();
        // A full merge destroys srcitem. Inspect the committed slot instead.
        // Partial stacks retain both GUIDs. Exchanges invalidate both old slots.
        if (exchanged || m_cons[srcconslot].find(srcitemslot)==m_cons[srcconslot].end())
            LOG_CHECK_ERROR(client.DoSendItemDelete(m_pOwner, srcconslot, srcitemslot));
        if (exchanged)
            LOG_CHECK_ERROR(client.DoSendItemDelete(m_pOwner, dstconslot, dstitemslot));
        const BOOL sent = client.DoSyncItemBag(m_pOwner);
        // WS bag snapshots cannot represent an empty equipment container.
        // Publish the committed equipment view even if its count is zero.
        if (srcconslot == CONSLOT_EQUIPPED && srcitemslot == NES_MAIN_HAND &&
            m_cons[CONSLOT_EQUIPPED].find(NES_MAIN_HAND) == m_cons[CONSLOT_EQUIPPED].end())
        {
            LOG_CHECK_ERROR(client.DoSyncRoleEquipData(m_pOwner, m_pOwner, 0));
            LOG_CHECK_ERROR(client.DoSendItemDelete(m_pOwner, CONSLOT_EQUIPPED, NES_MAIN_HAND));
        }
        LOG_CHECK_ERROR(sent);
    }
    // Defer costume refresh until the committed equipment change has reached the owner.
    cqyh::appearance::EquipmentVisualChanged(m_pOwner,srcconslot,srcitemslot);
    cqyh::appearance::EquipmentVisualChanged(m_pOwner,dstconslot,dstitemslot);
    if (IsAppearance(srcconslot, srcitemslot))
    {
        if (srcconslot == CONSLOT_HERO_EQUIPPED)
            CCliMessageHandler::GetInstance().DoSyncHeroAvatar(m_pOwner, srcconslot, srcitemslot, (dstitem ? dstitem->m_iteminfo.m_nTemplateID : 0));
        else
            CCliMessageHandler::GetInstance().DoSyncRoleAvatar(m_pOwner, srcconslot, srcitemslot, (dstitem ? dstitem->m_iteminfo.m_nTemplateID : 0),
                (dstitem && srcitemslot == NES_MAIN_HAND) ? GetRefineFx() : 0);
    }
    if (IsAppearance(dstconslot, dstitemslot))
    {
        if (dstconslot == CONSLOT_HERO_EQUIPPED)
            CCliMessageHandler::GetInstance().DoSyncHeroAvatar(m_pOwner, dstconslot, dstitemslot, srcitem->m_iteminfo.m_nTemplateID);
        else
            CCliMessageHandler::GetInstance().DoSyncRoleAvatar(m_pOwner, dstconslot, dstitemslot, srcitem->m_iteminfo.m_nTemplateID,
                dstitemslot == NES_MAIN_HAND ? GetRefineFx() : 0);
    }
#endif // _ROBOT

    CheckWeight();

    return errSuccess;
}

void CItemBag::_LoseDur(Item* item, INT16 dur, EItemLog reason)
{
#ifndef _ROBOT
    INT32 old_dur = 0;

    LOG_PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(dur > 0);

    // Supreme protects only the player's worn equipment; wargear energy,
    // bag consumables and hero equipment retain their original consumption.
    if(item->m_iteminfo.m_byConSlot==CONSLOT_EQUIPPED && item->m_pTemplate->m_byType==ITEMTYPE_EQUIP
        && item->m_pTemplate->m_bySubType!=ITEMSUBTYPE_EQUIP_OFFHAND
        && m_pOwner->GetWsPrivilege().State().Current()==cqyh::privilege::kSupremeType
        && m_pOwner->GetWsPrivilege().State().Active(CGameWorld::GetInstance().GetGameTime()))return;

    old_dur = item->m_iteminfo.m_nCurDur;
    item->m_iteminfo.m_nCurDur -= dur;
    if (item->m_iteminfo.m_nCurDur < 0)
    {
        item->m_iteminfo.m_nCurDur = 0;
    }

    if (item->m_pTemplate->m_byStat && item->m_pTemplate->m_byDurType == DURTYPE_STACK)
    {
        CCliMessageHandler::GetInstance().DoDLStatItem(
            m_pOwner->GetServerGroup(),
            item->m_pTemplate->m_nTemplateID,
            old_dur - item->m_iteminfo.m_nCurDur,
            0);
    }

    if (item->m_iteminfo.m_nCurDur == 0)
    {
        if (item->m_pTemplate->m_byDurType == DURTYPE_STACK ||
            item->m_pTemplate->m_byDurType == DURTYPE_USE ||
            item->m_pTemplate->m_byDurType == DURTYPE_NONE)
        {
            UINT8 conslot = item->m_iteminfo.m_byConSlot;
            UINT8 itemslot = item->m_iteminfo.m_byItemSlot;
            if (conslot == CONSLOT_EQUIPPED && old_dur > 0)
                item->OnUnEquip(m_pOwner, conslot==CONSLOT_RECOVER?0:EquipmentRefineLevel(itemslot), m_pOwner->GetClass(), conslot==CONSLOT_RECOVER?NES_WARGEAR:itemslot);
            CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner, conslot, itemslot);

            if (item->m_pTemplate->m_byLog)
            {
                CCliMessageHandler::GetInstance().DoDLLogItem(
                    m_pOwner->GetObjID(),
                    m_pOwner->GetServerGroup(),
                    item->m_iteminfo.m_llGuid,
                    item->m_pTemplate->m_nTemplateID,
                    1,
                    reason,
                    ITEMACTION_DEL,
                    0);
            }

            BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(item);
            LOG_CHECK_ERROR(bItemRet);
            m_cons[conslot].erase(itemslot);

            CheckWeight();

            return;
        }
    }

    if (item->m_iteminfo.m_byConSlot == CONSLOT_EQUIPPED)
    {
        if (old_dur)
        {
            CCliMessageHandler::GetInstance().DoSendEquipDurChange(m_pOwner, CONSLOT_EQUIPPED, item->m_iteminfo.m_byItemSlot, item->m_iteminfo.m_nCurDur);

            if (item->m_iteminfo.m_nCurDur == 0)
            {
                item->OnUnEquip(m_pOwner, EquipmentRefineLevel(item->m_iteminfo.m_byItemSlot), m_pOwner->GetClass(), item->m_iteminfo.m_byItemSlot);
            }
        }
    }
    else
    {
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner, item);
    }

Exit0:
    return;

#endif // _ROBOT
}

void CItemBag::_AddItemToSoldList(Item* item)
{
    LOG_PROCESS_ERROR(item);

    while (m_soldlist.size() >= MAX_SOLD_ITEMS)
    {
        Item* solditem = m_soldlist.front();
        BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(solditem);
        LOG_CHECK_ERROR(bItemRet);
        m_soldlist.pop_front();
    }

    m_soldlist.push_back(item);

Exit0:
    return;
}

void CItemBag::_OnUseItemSuccess(UINT8 conslot, UINT8 itemslot, Item* item)
{
    cqyh::rogue::BreakStealth(m_pOwner);
    if (item->m_pTemplate->m_nSelfCoolDown)
    {
        INT32 nCoolDownFrm = item->m_pTemplate->m_nSelfCoolDown;
        m_pOwner->AddCooldown(MakeCoolDownID(COOLDOWN_ITEM, item->m_pTemplate->m_nTemplateID), nCoolDownFrm);
    }

    if (item->m_pTemplate->m_nCdGrpCount > 0)
    {
        for (INT32 i = 0; i < item->m_pTemplate->m_nCdGrpCount; i++)
        {
            INT32 nCoolDownFrm = item->m_pTemplate->m_CdGrp[i].m_nCdGrpValue;
            m_pOwner->AddCooldown(MakeCoolDownID(COOLDOWN_GROUP, item->m_pTemplate->m_CdGrp[i].m_nCdGrpID), nCoolDownFrm);
        }
    }

    CStatistic::GetInstance().OnUseItem(m_pOwner, item);

    const auto templateId = item->m_pTemplate->m_nTemplateID;
    if (templateId == 111114)
        cqyh::achievement::RecordCount(m_pOwner, cqyh::achievement::HolyStonesUsed);
    if (templateId == 80003)
    {
        cqyh::achievement::RecordCount(m_pOwner, cqyh::achievement::BlessingOilsUsed);
        const auto* weapon = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
        if (weapon)
            cqyh::achievement::RecordHighest(m_pOwner, cqyh::achievement::HighestWeaponLuck,
                weapon->m_iteminfo.m_byLuck);
    }

    if (item->m_pTemplate->m_byDurType == DURTYPE_STACK || item->m_pTemplate->m_byDurType == DURTYPE_USE)
    {
        _LoseDur(item, 1, ITEMLOG_USE_ITEM);
    }
    else if (item->m_pTemplate->m_byDurType == DURTYPE_DEPOSIT)
    {
        DeleteItemPos(conslot, itemslot, 1, ITEMLOG_USE_ITEM, 0);
    }
}

void CItemBag::_ClearRandomizeItem()
{
    if (m_randomize_item)
    {
        BOOL bItemRet = CItemMgr::GetInstance().DestroyItem(m_randomize_item);
        LOG_CHECK_ERROR(bItemRet);
        m_randomize_item = NULL;
    }
}

INT32 CItemBag::_GetPow(const Item* item) const
{
    const EQUIP_DATA* equip_data = NULL;
    INT32 p = 0;

    LOG_PROCESS_ERROR(item->m_pTemplate->m_byType == ITEMTYPE_EQUIP);
    equip_data = (const EQUIP_DATA*)item->m_pTemplate;

    p = equip_data->m_nPow;

    if (item->m_iteminfo.m_byLuck > 0)
        p = p * (20 + item->m_iteminfo.m_byLuck) / 20;

    for (UINT8 i = 0; i < MAX_RANDOM_ATTR_COUNT + 1; i++)
    {
        if (item->m_iteminfo.GetRandomAttribute(i))
        {
            const ATTRIBUTE_DATA* attr_data = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(item->m_iteminfo.GetRandomAttribute(i));
            LOG_PROCESS_ERROR(attr_data);
            p += attr_data->m_nPow;
        }
    }

    for (UINT8 i = 0; i < MAX_SOCKET_COUNT; i++)
    {
        if (item->m_iteminfo.m_nSoulID[i])
        {
            const SOUL_DATA* soul_data = CDataManager<SOUL_DATA>::GetInstance().GetData(item->m_iteminfo.m_nSoulID[i]);
            LOG_PROCESS_ERROR(soul_data);
            p += soul_data->m_pAttrData->m_nPow;
        }

        if (item->m_iteminfo.GetSocketType(i) != SOCKET_NONE)
        {
            p += 10;
        }
    }

    p += (cqyh::weapon_points::Total(item->m_iteminfo)) * 5;
    p += cqyh::holy_stone::Stats[cqyh::holy_stone::Level(item->m_iteminfo.m_nTemplateID,item->m_iteminfo.m_dwSocketCombination)].power;

Exit0:
    return p;
}

INT32 CItemBag::_GetSellPrice(const Item* item) const
{
    INT32 sell_price = 0;

    LOG_PROCESS_ERROR(item);
    LOG_PROCESS_ERROR(item->m_pTemplate->m_nDur > 0);

    sell_price = item->m_pTemplate->m_nSellPrice;
    LOG_PROCESS_ERROR(sell_price > 0);

    if (item->m_pTemplate->m_byDurType == DURTYPE_STACK)
    {
        sell_price *= item->m_iteminfo.m_nCurDur;
    }
    else if (item->m_pTemplate->m_byDurType == DURTYPE_USE)
    {
        sell_price = sell_price * item->m_iteminfo.m_nCurDur / item->m_pTemplate->m_nDur;
    }
    else if (item->m_pTemplate->m_byDurType == DURTYPE_EQUIP)
    {
        //Random attributes
        for (INT32 i = 0; i < MAX_RANDOM_ATTR_COUNT + 1; i++)
        {
            if (item->m_iteminfo.GetRandomAttribute(i))
            {
                const ATTRIBUTE_DATA* attr_data = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(item->m_iteminfo.GetRandomAttribute(i));
                if (attr_data)
                    sell_price += attr_data->m_nPow * 100;
            }
        }

        //Soul fusion attributes
        for (INT32 i = 0; i < MAX_SOCKET_COUNT; i++)
        {
            if (item->m_iteminfo.m_nSoulID[i])
            {
                const SOUL_DATA* soul_data = CDataManager<SOUL_DATA>::GetInstance().GetData(item->m_iteminfo.m_nSoulID[i]);
                if (soul_data)
                {
                    const ATTRIBUTE_DATA* attr_data = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(soul_data->m_nAttrID);
                    if (attr_data)
                        sell_price += attr_data->m_nPow * 100;
                }
            }
            else if (item->m_iteminfo.GetSocketType(i) != SOCKET_NONE)
            {
                sell_price += EMPTY_SOCKET_SELL_PRICE;
            }
        }

        //Soul forging attributes
        for (INT32 i = 0; i < (cqyh::rune_presets::Tagged(item->m_iteminfo.m_wRune[4])?4:MAX_RUNE_COUNT); i++)
        {
            if (item->m_iteminfo.m_wRune[i])
                sell_price += RUNE_SELL_PRICE;
        }

        //Luck and curse
        sell_price += abs(item->m_iteminfo.m_byLuck);

        //Upgrade attributes
        sell_price += cqyh::weapon_points::Total(item->m_iteminfo) * 100;

        //Shop sale price = (full-durability price * 90%) * (current durability / maximum durability) + full-durability price * 10%
        sell_price = ((INT64)sell_price * 9 * item->m_iteminfo.m_nCurDur / item->m_pTemplate->m_nDur + sell_price) / 10;
    }

    if (sell_price <= 0)
        sell_price = 1;

    return sell_price;

Exit0:
    return 0;
}

UINT32 CItemBag::_GetPkDropChance(Item* item, UINT8 isplayer, UINT8 namecolor)
{
    LOG_PROCESS_ERROR(namecolor < rncTotal);

    if (item->m_iteminfo.m_byConSlot == CONSLOT_EQUIPPED)
    {
        UINT32 isweapon = (item->m_pTemplate->m_byType == ITEMTYPE_EQUIP && item->m_pTemplate->m_bySubType == ITEMSUBTYPE_EQUIP_WEAPON) ? 1 : 0;
        const PK_DROP_RATE_DATA* rate_data = CDataManager<PK_DROP_RATE_DATA>::GetInstance().GetData(
            PK_DROP_RATE_DATA::MakeKey(item->m_pTemplate->m_byColor, isweapon, isplayer));

        LOG_PROCESS_ERROR(rate_data);

        return rate_data->m_dwDropRate[namecolor];
    }
    else
    {
        if (isplayer)
        {
            if (item->m_pTemplate->m_byExpensiveItem)
                return g_GWConfig.nBagExpensiveItemDropRateByPlayer[namecolor];
            else
                return g_GWConfig.nBagNormalItemDropRateByPlayer[namecolor];
        }
        else
        {
            if (item->m_pTemplate->m_byExpensiveItem)
                return g_GWConfig.nBagExpensiveItemDropRateByNonPlayer[namecolor];
            else
                return g_GWConfig.nBagNormalItemDropRateByNonPlayer[namecolor];
        }
    }

Exit0:
    return 0;
}

INT32 CItemBag::_GetArmorWeight() const
{
    INT32 weight = 0;
    for (CConIt it = m_cons[CONSLOT_EQUIPPED].lower_bound(NES_BODY); it != m_cons[CONSLOT_EQUIPPED].end(); ++it)
    {
        weight += it->second->GetWeight();
    }
    return weight;
}

INT32 CItemBag::_GetBagWeight() const
{
    INT32 weight = 0;
    for (CConIt it = m_cons[CONSLOT_DEFAULT].begin(); it != m_cons[CONSLOT_DEFAULT].end(); ++it)
    {
        weight += it->second->GetWeight();
    }
    return weight;
}

void CItemBag::CheckWeight()
{
    static BOOL aura_init = FALSE;
    static CAuraTemplate* weapon_aura, * armor_aura, * bag_aura;

    Item* weapon = GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    BOOL bWeaponOverWeight;
    BOOL bArmorOverWeight;
    BOOL bBagOverWeight;

    if (!aura_init)
    {
        weapon_aura = CSpellConfig::GetInstance().FindAuraTemplate(g_GWConfig.nWeaponOverWeightAuraID);
        LOG_PROCESS_ERROR(weapon_aura);

        armor_aura = CSpellConfig::GetInstance().FindAuraTemplate(g_GWConfig.nArmorOverWeightAuraID);
        LOG_PROCESS_ERROR(armor_aura);

        bag_aura = CSpellConfig::GetInstance().FindAuraTemplate(g_GWConfig.nBagOverWeightAuraID);
        LOG_PROCESS_ERROR(bag_aura);

        aura_init = TRUE;
    }

    bWeaponOverWeight = weapon ? weapon->GetWeight() > m_pOwner->GetAttr(catWeaponWeightLmt) : FALSE;
    bArmorOverWeight = _GetArmorWeight() > m_pOwner->GetAttr(catArmorWeightLmt);
    bBagOverWeight = _GetBagWeight() > m_pOwner->GetAttr(catBagWeightLmt);

    if (bWeaponOverWeight && m_pWeaponAura == NULL)
    {
        m_pWeaponAura = m_pOwner->AppendAura(weapon_aura, m_pOwner, m_pOwner->GetObjID(), NULL, 0, 0, 0, 0);
    }
    if (!bWeaponOverWeight && m_pWeaponAura)
    {
        m_pOwner->RemoveAura(m_pWeaponAura, TRUE);
        m_pWeaponAura = NULL;
    }
    if (bArmorOverWeight && m_pArmorAura == NULL)
    {
        m_pArmorAura = m_pOwner->AppendAura(armor_aura, m_pOwner, m_pOwner->GetObjID(), NULL, 0, 0, 0, 0);
    }
    if (!bArmorOverWeight && m_pArmorAura)
    {
        m_pOwner->RemoveAura(m_pArmorAura, TRUE);
        m_pArmorAura = NULL;
    }
    if (bBagOverWeight && m_pBagAura == NULL)
    {
        m_pBagAura = m_pOwner->AppendAura(bag_aura, m_pOwner, m_pOwner->GetObjID(), NULL, 0, 0, 0, 0);
    }
    if (!bBagOverWeight && m_pBagAura)
    {
        m_pOwner->RemoveAura(m_pBagAura, TRUE);
        m_pBagAura = NULL;
    }
Exit0:
    return;
}

Item* CItemBag::GetItem(UINT8 conslot, UINT8 itemslot)
{
    if (!_CheckValidItemPos(conslot, itemslot))
        return NULL;

    ConIt it = m_cons[conslot].find(itemslot);
    if (it == m_cons[conslot].end())
        return NULL;

    return it->second;
}

#ifdef _ROBOT

void CItemBag::SetContainerSize(UINT8 conslot, UINT8 consize)
{
    LOG_PROCESS_ERROR(conslot < CONSLOT_COUNT);
    m_con_sizes[conslot] = consize;

Exit0:
    return;
}

void CItemBag::OnItemChange(const ItemInfo& iteminfo)
{
    Item* item = NULL;

    LOG_PROCESS_ERROR(_CheckValidItemPos(iteminfo.m_byConSlot, iteminfo.m_byItemSlot));

    item = GetItem(iteminfo.m_byConSlot, iteminfo.m_byItemSlot);
    if (item == NULL)
    {
        item = CGameWorld::GetInstance().NewItem(iteminfo.m_llGuid);
        LOG_PROCESS_ERROR(item);
        m_cons[iteminfo.m_byConSlot][iteminfo.m_byItemSlot] = item;
    }

    item->m_pTemplate = GetItemData(iteminfo.m_nTemplateID);
    LOG_PROCESS_ERROR(item->m_pTemplate);
    item->m_iteminfo = iteminfo;

Exit0:
    return;
}

void CItemBag::OnItemDelete(UINT8 conslot, UINT8 itemslot)
{
    Item* item = NULL;

    LOG_PROCESS_ERROR(_CheckValidItemPos(conslot, itemslot));

    item = GetItem(conslot, itemslot);

    LOG_PROCESS_ERROR(item);

    CGameWorld::GetInstance().DelItem(item);
    m_cons[conslot].erase(itemslot);

Exit0:
    return;
}

void CItemBag::OnItemSwap(UINT8 srcconslot, UINT8 srcitemslot, UINT8 dstconslot, UINT8 dstitemslot)
{
    Item* srcitem;
    Item* dstitem;

    LOG_PROCESS_ERROR(_CheckValidItemPos(srcconslot, srcitemslot));
    LOG_PROCESS_ERROR(_CheckValidItemPos(dstconslot, dstitemslot));

    srcitem = GetItem(srcconslot, srcitemslot);
    dstitem = GetItem(dstconslot, dstitemslot);

    LOG_PROCESS_ERROR(srcitem);

    if (dstitem)
    {
        srcitem->m_iteminfo.m_byConSlot = dstconslot;
        srcitem->m_iteminfo.m_byItemSlot = dstitemslot;
        dstitem->m_iteminfo.m_byConSlot = srcconslot;
        dstitem->m_iteminfo.m_byItemSlot = srcitemslot;

        m_cons[srcconslot][srcitemslot] = dstitem;
        m_cons[dstconslot][dstitemslot] = srcitem;
    }
    else
    {
        srcitem->m_iteminfo.m_byConSlot = dstconslot;
        srcitem->m_iteminfo.m_byItemSlot = dstitemslot;

        m_cons[srcconslot].erase(srcitemslot);
        m_cons[dstconslot][dstitemslot] = srcitem;
    }

Exit0:
    return;
}

#endif // _ROBOT

#ifndef _ROBOT
#include "ws_rune_transfer_costs.inc"
#include "ws_weapon_craft.inc"
#include "ws_rune_service.inc"
#include "ws_guild_gift.inc"
#endif

#ifndef _ROBOT
#include "ws_scholar_compound.inc"
#endif

#include "ws_excellent_refine.inc"

namespace HaoyuExchange {
struct Rule {int id,lo,hi,low,high;const char* name;};
static const Rule rules[]={
 {99900022,2,4,4,6,reinterpret_cast<const char*>(u8"井中月")},
 {99900023,2,4,4,6,reinterpret_cast<const char*>(u8"血饮")},
 {99900024,2,4,4,6,reinterpret_cast<const char*>(u8"无极棍")},
 {99900025,20,30,32,48,reinterpret_cast<const char*>(u8"裁决之杖")},
 {99900026,280,420,400,600,reinterpret_cast<const char*>(u8"屠龙")},
 {99900027,20,30,32,48,reinterpret_cast<const char*>(u8"龙纹剑")},
 {99900028,20,30,32,48,reinterpret_cast<const char*>(u8"骨玉权杖")},
 {99900029,280,420,400,600,reinterpret_cast<const char*>(u8"嗜魂法杖")},
 {99900031,20,30,32,48,reinterpret_cast<const char*>(u8"逍遥扇")},
 {99900032,20,30,32,48,reinterpret_cast<const char*>(u8"怒斩")},
 {99900033,20,30,32,48,reinterpret_cast<const char*>(u8"龙牙")},
 {99900044,280,420,400,600,reinterpret_cast<const char*>(u8"倚天剑")},
 {99900055,2,4,4,6,reinterpret_cast<const char*>(u8"赤影")},
 {99900056,20,30,32,48,reinterpret_cast<const char*>(u8"龙爪手")},
 {99900057,20,30,32,48,reinterpret_cast<const char*>(u8"霜影")},
 {99900058,280,420,400,600,reinterpret_cast<const char*>(u8"黯灭轮")},
 {99900076,2,4,4,6,reinterpret_cast<const char*>(u8"沉锋")},
 {99900077,20,30,32,48,reinterpret_cast<const char*>(u8"猎首")},
 {99900078,20,30,32,48,reinterpret_cast<const char*>(u8"血染")},
 {99900079,280,420,400,600,reinterpret_cast<const char*>(u8"擎龙")},
 {99900105,2,4,4,6,reinterpret_cast<const char*>(u8"青虹")},
 {99900106,20,30,32,48,reinterpret_cast<const char*>(u8"虎咆")},
 {99900107,20,30,32,48,reinterpret_cast<const char*>(u8"横江")},
 {99900108,280,420,400,600,reinterpret_cast<const char*>(u8"龙炎")},
 {99900205,2,4,4,6,reinterpret_cast<const char*>(u8"明心")},
 {99900206,20,30,32,48,reinterpret_cast<const char*>(u8"龙翼")},
 {99900207,20,30,32,48,reinterpret_cast<const char*>(u8"明王")},
 {99900208,280,420,400,600,reinterpret_cast<const char*>(u8"轮回")},
 {99920017,1,1,1,3,reinterpret_cast<const char*>(u8"绿色项链")},
 {99920018,1,1,1,3,reinterpret_cast<const char*>(u8"灵魂项链")},
 {99920019,1,1,1,3,reinterpret_cast<const char*>(u8"恶魔铃铛")},
 {99920027,13,19,16,24,reinterpret_cast<const char*>(u8"圣战项链")},
 {99920028,13,19,16,24,reinterpret_cast<const char*>(u8"法神项链")},
 {99920029,13,19,16,24,reinterpret_cast<const char*>(u8"天尊项链")},
 {99920032,32,48,40,60,reinterpret_cast<const char*>(u8"雷霆项链")},
 {99920033,32,48,40,60,reinterpret_cast<const char*>(u8"烈焰项链")},
 {99920034,32,48,40,60,reinterpret_cast<const char*>(u8"光芒项链")},
 {99920045,1,1,1,3,reinterpret_cast<const char*>(u8"芒星项链")},
 {99920046,13,19,16,24,reinterpret_cast<const char*>(u8"风暴项链")},
 {99920047,32,48,40,60,reinterpret_cast<const char*>(u8"风行项链")},
 {99920074,1,1,1,3,reinterpret_cast<const char*>(u8"神射项链")},
 {99920075,13,19,16,24,reinterpret_cast<const char*>(u8"箭灵项链")},
 {99920076,32,48,40,60,reinterpret_cast<const char*>(u8"玄冰项链")},
 {99920084,1,1,1,3,reinterpret_cast<const char*>(u8"铁虎项链")},
 {99920085,13,19,16,24,reinterpret_cast<const char*>(u8"虎贲项链")},
 {99920086,32,48,40,60,reinterpret_cast<const char*>(u8"天诛凶链")},
 {99920204,1,1,1,3,reinterpret_cast<const char*>(u8"迷宫项链")},
 {99920205,13,19,16,24,reinterpret_cast<const char*>(u8"鬼面珠链")},
 {99920206,32,48,40,60,reinterpret_cast<const char*>(u8"妖羽项链")},
 {99930019,1,1,1,3,reinterpret_cast<const char*>(u8"力量戒指")},
 {99930020,1,1,1,3,reinterpret_cast<const char*>(u8"紫碧螺")},
 {99930021,1,1,1,3,reinterpret_cast<const char*>(u8"泰坦戒指")},
 {99930033,13,19,16,24,reinterpret_cast<const char*>(u8"圣战戒指")},
 {99930034,13,19,16,24,reinterpret_cast<const char*>(u8"法神戒指")},
 {99930035,13,19,16,24,reinterpret_cast<const char*>(u8"天尊戒指")},
 {99930038,32,48,40,60,reinterpret_cast<const char*>(u8"雷霆战戒")},
 {99930039,32,48,40,60,reinterpret_cast<const char*>(u8"烈焰魔戒")},
 {99930040,32,48,40,60,reinterpret_cast<const char*>(u8"光芒道戒")},
 {99930049,1,1,1,3,reinterpret_cast<const char*>(u8"芒星戒指")},
 {99930050,13,19,16,24,reinterpret_cast<const char*>(u8"风暴戒指")},
 {99930051,32,48,40,60,reinterpret_cast<const char*>(u8"风行暗戒")},
 {99930075,1,1,1,3,reinterpret_cast<const char*>(u8"射手指环")},
 {99930076,13,19,16,24,reinterpret_cast<const char*>(u8"箭灵戒指")},
 {99930077,32,48,40,60,reinterpret_cast<const char*>(u8"玄冰指环")},
 {99930085,1,1,1,3,reinterpret_cast<const char*>(u8"铁虎指环")},
 {99930086,13,19,16,24,reinterpret_cast<const char*>(u8"虎贲戒指")},
 {99930087,32,48,40,60,reinterpret_cast<const char*>(u8"天诛血戒")},
 {99930095,1,1,1,3,reinterpret_cast<const char*>(u8"石骨指环")},
 {99930096,13,19,16,24,reinterpret_cast<const char*>(u8"鬼面戒指")},
 {99930097,32,48,40,60,reinterpret_cast<const char*>(u8"妖瞳戒指")},
 {99940010,1,1,1,3,reinterpret_cast<const char*>(u8"三眼手镯")},
 {99940012,1,1,1,3,reinterpret_cast<const char*>(u8"骑士手镯")},
 {99940016,1,1,1,3,reinterpret_cast<const char*>(u8"龙之手镯")},
 {99940021,1,1,1,3,reinterpret_cast<const char*>(u8"阎罗手套")},
 {99940024,13,19,16,24,reinterpret_cast<const char*>(u8"圣战手镯")},
 {99940025,13,19,16,24,reinterpret_cast<const char*>(u8"法神手镯")},
 {99940026,13,19,16,24,reinterpret_cast<const char*>(u8"天尊手镯")},
 {99940030,32,48,40,60,reinterpret_cast<const char*>(u8"雷霆护腕")},
 {99940031,32,48,40,60,reinterpret_cast<const char*>(u8"烈焰护腕")},
 {99940032,32,48,40,60,reinterpret_cast<const char*>(u8"光芒护腕")},
 {99940038,1,1,1,3,reinterpret_cast<const char*>(u8"芒星手镯")},
 {99940039,13,19,16,24,reinterpret_cast<const char*>(u8"风暴手镯")},
 {99940040,32,48,40,60,reinterpret_cast<const char*>(u8"风行护腕")},
 {99940073,1,1,1,3,reinterpret_cast<const char*>(u8"血狮腕带")},
 {99940074,13,19,16,24,reinterpret_cast<const char*>(u8"箭灵手镯")},
 {99940075,32,48,40,60,reinterpret_cast<const char*>(u8"玄冰手镯")},
 {99940083,1,1,1,3,reinterpret_cast<const char*>(u8"铁虎腕轮")},
 {99940084,13,19,16,24,reinterpret_cast<const char*>(u8"虎贲手镯")},
 {99940085,32,48,40,60,reinterpret_cast<const char*>(u8"天诛邪镯")},
 {99940093,1,1,1,3,reinterpret_cast<const char*>(u8"尊主手环")},
 {99940094,13,19,16,24,reinterpret_cast<const char*>(u8"鬼面之镯")},
 {99940095,32,48,40,60,reinterpret_cast<const char*>(u8"妖鳞之镯")},
 {99990501,1,1,1,3,reinterpret_cast<const char*>(u8"黑铁头盔(圣战)")},
 {99990511,1,1,1,3,reinterpret_cast<const char*>(u8"黑铁头盔")},
 {99990521,1,1,1,3,reinterpret_cast<const char*>(u8"黑铁头盔(法神)")},
 {99990531,1,1,1,3,reinterpret_cast<const char*>(u8"黑铁头盔(天尊)")},
 {99990541,1,1,1,3,reinterpret_cast<const char*>(u8"黑铁头盔(影刺)")},
 {99990551,1,1,1,3,reinterpret_cast<const char*>(u8"黑铁头盔(箭灵)")},
 {99990561,1,1,1,3,reinterpret_cast<const char*>(u8"黑铁头盔(龙枪)")},
 {99990571,1,1,1,3,reinterpret_cast<const char*>(u8"黑铁头盔(妖师)")},
 {99980513,1,3,2,4,reinterpret_cast<const char*>(u8"战神盔甲")},
 {99990513,1,3,2,4,reinterpret_cast<const char*>(u8"战神盔甲6")},
 {99980523,1,3,2,4,reinterpret_cast<const char*>(u8"恶魔长袍")},
 {99990523,1,3,2,4,reinterpret_cast<const char*>(u8"恶魔长袍6")},
 {99980533,1,3,2,4,reinterpret_cast<const char*>(u8"幽灵战衣")},
 {99990533,1,3,2,4,reinterpret_cast<const char*>(u8"幽灵战衣6")},
 {99980543,1,3,2,4,reinterpret_cast<const char*>(u8"风侠短袍")},
 {99990543,1,3,2,4,reinterpret_cast<const char*>(u8"风侠短袍6")},
 {99980553,1,3,2,4,reinterpret_cast<const char*>(u8"兽骨猎袍")},
 {99990553,1,3,2,4,reinterpret_cast<const char*>(u8"兽骨猎袍6")},
 {99980563,1,3,2,4,reinterpret_cast<const char*>(u8"陷阵之甲")},
 {99990563,1,3,2,4,reinterpret_cast<const char*>(u8"陷阵之甲6")},
 {99980573,1,3,2,4,reinterpret_cast<const char*>(u8"迷宫风衣")},
 {99990573,1,3,2,4,reinterpret_cast<const char*>(u8"迷宫风衣6")},
 {99990611,13,19,16,24,reinterpret_cast<const char*>(u8"圣战头盔")},
 {99990621,13,19,16,24,reinterpret_cast<const char*>(u8"法神头盔")},
 {99990631,13,19,16,24,reinterpret_cast<const char*>(u8"天尊头盔")},
 {99990641,13,19,16,24,reinterpret_cast<const char*>(u8"风暴头盔")},
 {99990651,13,19,16,24,reinterpret_cast<const char*>(u8"箭灵头盔")},
 {99990661,13,19,16,24,reinterpret_cast<const char*>(u8"龙枪头盔")},
 {99990671,13,19,16,24,reinterpret_cast<const char*>(u8"妖灵头盔")},
 {99980613,16,24,32,48,reinterpret_cast<const char*>(u8"天魔神甲")},
 {99990613,16,24,32,48,reinterpret_cast<const char*>(u8"圣战宝甲")},
 {99980623,16,24,32,48,reinterpret_cast<const char*>(u8"法神披风")},
 {99990623,16,24,32,48,reinterpret_cast<const char*>(u8"霓裳羽衣")},
 {99980633,16,24,32,48,reinterpret_cast<const char*>(u8"天尊道袍")},
 {99990633,16,24,32,48,reinterpret_cast<const char*>(u8"天师长袍")},
 {99980643,16,24,32,48,reinterpret_cast<const char*>(u8"耀阳赤衣")},
 {99990643,16,24,32,48,reinterpret_cast<const char*>(u8"暗影赤衣")},
 {99980653,16,24,32,48,reinterpret_cast<const char*>(u8"箭灵铠甲")},
 {99990653,16,24,32,48,reinterpret_cast<const char*>(u8"羽灵护甲")},
 {99980663,16,24,32,48,reinterpret_cast<const char*>(u8"龙枪神甲")},
 {99990663,16,24,32,48,reinterpret_cast<const char*>(u8"龙枪宝甲")},
 {99980673,16,24,32,48,reinterpret_cast<const char*>(u8"兽血蛮甲")},
 {99990673,16,24,32,48,reinterpret_cast<const char*>(u8"兽血灵甲")},
 {99980713,240,360,400,600,reinterpret_cast<const char*>(u8"雷霆战甲")},
 {99990713,240,360,400,600,reinterpret_cast<const char*>(u8"雷霆战甲6")},
 {99980723,240,360,400,600,reinterpret_cast<const char*>(u8"烈焰魔衣")},
 {99990723,240,360,400,600,reinterpret_cast<const char*>(u8"烈焰魔衣6")},
 {99980733,240,360,400,600,reinterpret_cast<const char*>(u8"光芒道袍")},
 {99990733,240,360,400,600,reinterpret_cast<const char*>(u8"光芒道袍6")},
 {99980743,240,360,400,600,reinterpret_cast<const char*>(u8"风行盾甲")},
 {99990743,240,360,400,600,reinterpret_cast<const char*>(u8"风行盾甲6")},
 {99980753,240,360,400,600,reinterpret_cast<const char*>(u8"玄冰战甲")},
 {99990753,240,360,400,600,reinterpret_cast<const char*>(u8"玄冰战甲6")},
 {99980763,240,360,400,600,reinterpret_cast<const char*>(u8"天诛魔甲")},
 {99990763,240,360,400,600,reinterpret_cast<const char*>(u8"天诛魔甲6")},
 {99980773,240,360,400,600,reinterpret_cast<const char*>(u8"妖鬼法袍")},
 {99990773,240,360,400,600,reinterpret_cast<const char*>(u8"道帝护肩·绝品")},
 {99920039,52,78,112,168,reinterpret_cast<const char*>(u8"战神项链")},
 {99920040,52,78,112,168,reinterpret_cast<const char*>(u8"圣魔项链")},
 {99920041,52,78,112,168,reinterpret_cast<const char*>(u8"真魂项链")},
 {99920048,52,78,112,168,reinterpret_cast<const char*>(u8"冥王项链")},
 {99920077,52,78,112,168,reinterpret_cast<const char*>(u8"晶爪项链")},
 {99920087,52,78,112,168,reinterpret_cast<const char*>(u8"龙王项链")},
 {99920207,52,78,112,168,reinterpret_cast<const char*>(u8"明尊项链")},
 {99930042,52,78,112,168,reinterpret_cast<const char*>(u8"战神戒指")},
 {99930043,52,78,112,168,reinterpret_cast<const char*>(u8"圣魔戒指")},
 {99930044,52,78,112,168,reinterpret_cast<const char*>(u8"真魂戒指")},
 {99930052,52,78,112,168,reinterpret_cast<const char*>(u8"冥王戒指")},
 {99930078,52,78,112,168,reinterpret_cast<const char*>(u8"陨晶之戒")},
 {99930088,52,78,112,168,reinterpret_cast<const char*>(u8"龙王之戒")},
 {99930098,52,78,112,168,reinterpret_cast<const char*>(u8"明尊之戒")},
 {99940033,52,78,112,168,reinterpret_cast<const char*>(u8"战神手镯")},
 {99940034,52,78,112,168,reinterpret_cast<const char*>(u8"圣魔手镯")},
 {99940035,52,78,112,168,reinterpret_cast<const char*>(u8"真魂手镯")},
 {99940041,52,78,112,168,reinterpret_cast<const char*>(u8"冥王手镯")},
 {99940076,52,78,112,168,reinterpret_cast<const char*>(u8"晶喙之镯")},
 {99940086,52,78,112,168,reinterpret_cast<const char*>(u8"龙王之腕")},
 {99940096,52,78,112,168,reinterpret_cast<const char*>(u8"明尊手镯")},
 {99900037,400,600,640,960,reinterpret_cast<const char*>(u8"开天")},
 {99900038,400,600,640,960,reinterpret_cast<const char*>(u8"玄天")},
 {99900039,400,600,640,960,reinterpret_cast<const char*>(u8"镇天")},
 {99900059,400,600,640,960,reinterpret_cast<const char*>(u8"破天")},
 {99900081,400,600,640,960,reinterpret_cast<const char*>(u8"焚天")},
 {99900110,400,600,640,960,reinterpret_cast<const char*>(u8"惊天")},
 {99900210,400,600,640,960,reinterpret_cast<const char*>(u8"吞天")},
 {99980803,336,504,480,720,reinterpret_cast<const char*>(u8"凤天魔甲(圣战)")},
 {99990803,336,504,480,720,reinterpret_cast<const char*>(u8"凰天魔衣(圣战)")},
 {99980813,336,504,480,720,reinterpret_cast<const char*>(u8"凤天魔甲")},
 {99990813,336,504,480,720,reinterpret_cast<const char*>(u8"凰天魔衣")},
 {99980823,336,504,480,720,reinterpret_cast<const char*>(u8"凤天魔甲(法神)")},
 {99990823,336,504,480,720,reinterpret_cast<const char*>(u8"凰天魔衣(法神)")},
 {99980833,336,504,480,720,reinterpret_cast<const char*>(u8"凤天魔甲(天尊)")},
 {99990833,336,504,480,720,reinterpret_cast<const char*>(u8"凰天魔衣(天尊)")},
 {99980843,336,504,480,720,reinterpret_cast<const char*>(u8"凤天魔甲(影刺)")},
 {99990843,336,504,480,720,reinterpret_cast<const char*>(u8"凰天魔衣(影刺)")},
 {99980853,336,504,480,720,reinterpret_cast<const char*>(u8"凤天魔甲(箭灵)")},
 {99990853,336,504,480,720,reinterpret_cast<const char*>(u8"凰天魔衣(箭灵)")},
 {99980863,336,504,480,720,reinterpret_cast<const char*>(u8"凤天魔甲(龙枪)")},
 {99990863,336,504,480,720,reinterpret_cast<const char*>(u8"凰天魔衣(龙枪)")},
 {99980873,336,504,480,720,reinterpret_cast<const char*>(u8"凤天魔甲(妖师)")},
 {99990873,336,504,480,720,reinterpret_cast<const char*>(u8"凰天魔衣(妖师)")},
};
struct Quote{WsExcellentRefine::Preview preview; int code;};
static std::map<unsigned,Quote> quotes;
static int serial=875000;
const Rule* Find(Item* p){
    if(!p||p->m_pTemplate->m_byType!=ITEMTYPE_EQUIP||p->m_iteminfo.m_byIdentified!=IDENTIFY_TYPE_YES)return nullptr;
    bool excellent=false;for(int i=0;i<5;i++)if(p->m_iteminfo.GetRandomAttribute(i))excellent=true;
    if(excellent)for(auto& rule:rules)if(rule.id==p->m_iteminfo.m_nTemplateID)return &rule;
    return nullptr;
}
bool Select(CRole* r,int op){
    if(op<874000||op>=890000)return false;
    auto& handler=CCliMessageHandler::GetInstance();
    auto* npc=CGameWorld::GetInstance().FindNpc(r->GetInteractNpc());
    if(!npc||!npc->GetNpcData()||(npc->GetNpcData()->nTemplateID!=6600&&npc->GetNpcData()->nTemplateID!=6476)||r->CanInteract(npc)!=errSuccess||r->IsDead()||
       r->GetMoveState()==CMS_STALL||r->GetTrade()->IsTrading())return true;
    auto text=[](auto p){return reinterpret_cast<const char*>(p);};
    auto reply=[&](std::string s){handler.DoOpenDialog(r,npc->GetObjID(),(std::string("<#Dft>")+s).c_str());};
    auto* bag=r->GetItemBag();UINT8 sizes[CONSLOT_COUNT]{};bag->GetContainerSizes(sizes);
    int size=sizes[CONSLOT_DEFAULT];auto now=CGameWorld::GetInstance().GetGameTime();
    if(op>=874560 && op<=874563){
        if(npc->GetNpcData()->nTemplateID!=6600)return true;
        quotes.erase(r->GetObjID());
        auto page=[&](const char* message){
            reply(std::string(message)+text(u8"<br>请选择洗练材料，每次兑换 1 个。<#SO:874561>臻淬精华  100万金币<#SO/><#SO:874562>臻淬明珠  200万金币<#SO/><#SO:874563>臻淬宝玉  300万金币<#SO/>"));
            return true;
        };
        if(op==874560)return page(text(u8"兑换洗练材料"));
        const int ids[]={111140,111143,111144};
        const int index=op-874561, price=(index+1)*1000000;
        if(bag->GetMoney(MONEYTYPE_02,TRUE)<price)return page(text(u8"金币不足"));
        if(bag->SubMoney(MONEYTYPE_02,price,MONEYLOG_BUY_ITEM,npc->GetObjID())!=errSuccess)
            return page(text(u8"扣款失败，未兑换。"));
        if(bag->AddItem(ids[index],1,ITEMLOG_SHOP,0,FALSE)!=errSuccess){
            const int refund=bag->AddMoney(MONEYTYPE_02,price,MONEYLOG_BUY_ITEM,npc->GetObjID());
            if(refund!=errSuccess){
                INF("refine_exchange_refund_failed role=%u price=%d",r->GetObjID(),price);
                return page(text(u8"退款异常，请联系管理员。"));
            }
            return page(text(u8"兑换失败，金币已退回，请检查背包空间和负重。"));
        }
        handler.DoSaveRole(r,FALSE);
        INF("refine_exchange role=%u item=%d price=%d",r->GetObjID(),ids[index],price);
        const char* messages[]={text(u8"兑换成功，获得臻淬精华 ×1"),text(u8"兑换成功，获得臻淬明珠 ×1"),text(u8"兑换成功，获得臻淬宝玉 ×1")};
        return page(messages[index]);
    }
    if(op>=874600 && op<=874998)return true; // Retired dialog actions.
    if(op<875000){
        quotes.erase(r->GetObjID());
        if(op<874256){
            std::string menu=text(u8"选择背包中已鉴定且含极品属性的装备。确认提炼后原装备将消失。<br>");
            int shown=0;
            for(int i=op-874000;i<size;i++)if(auto* rule=Find(bag->GetItem(CONSLOT_DEFAULT,i))){
                if(shown++==6){menu+="<#SO:"+std::to_string(874000+i)+text(u8">下一页<#SO/>");break;}
                menu+="<#SO:"+std::to_string(874300+i)+">"+std::to_string(i+1)+" "+rule->name+"<#SO/>";
            }
            if(!shown)menu+=text(u8"没有符合条件的装备。");
            if(op!=874000)menu+=text(u8"<#SO:874000>首页<#SO/>");
            reply(menu);return true;
        }
        int slot=op-874300;if(slot<0||slot>=size)return true;
        auto* item=bag->GetItem(CONSLOT_DEFAULT,slot);auto* rule=Find(item);if(!rule)return true;
        auto& q=quotes[r->GetObjID()];auto& p=q.preview;p.before=item->m_iteminfo;
        p.owner=r;p.session=r->GetSessionID();p.scene=r->GetScene();p.until=now+30;p.slot=slot;
        q.code=serial++;if(serial>=890000)serial=875000;
        reply(std::string(text(u8"将永久消耗第"))+std::to_string(slot+1)+text(u8"格的")+rule->name+
              text(u8"，获得绑定臻淬精华 ")+std::to_string(rule->lo)+"~"+std::to_string(rule->hi)+
              text(u8" 和特级装备碎片 ")+std::to_string(rule->low)+"~"+std::to_string(rule->high)+
              text(u8"。<br><#SO:")+std::to_string(q.code)+text(u8">确认提炼<#SO/><#SO:874000>取消<#SO/>"));
        return true;
    }
    auto it=quotes.find(r->GetObjID());if(it==quotes.end()||op!=it->second.code)return true;
    auto p=it->second.preview;quotes.erase(it);
    auto* item=bag->GetItem(CONSLOT_DEFAULT,p.slot);auto* rule=Find(item);
    if(!rule||p.owner!=r||p.session!=r->GetSessionID()||p.scene!=r->GetScene()||p.until<=now||!WsExcellentRefine::Same(p.before,item->m_iteminfo)){
        reply(text(u8"装备或会话已变化，请重新选择。"));return true;
    }
    int slots[2]{},free=0;
    for(int i=0;i<size&&free<2;i++)if(!bag->GetItem(CONSLOT_DEFAULT,i))slots[free++]=i;
    if(free<2){reply(text(u8"请先留出两个背包空格。"));return true;}
    int amounts[]={rule->lo+g_Random(rule->hi-rule->lo+1),rule->low+g_Random(rule->high-rule->low+1)};
    int added=0;
    for(;added<2;added++){
        auto* v=CItemMgr::GetInstance().GenerateItem(added?110011:111140,amounts[added]);if(!v)break;
        v->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
        if(bag->AddItemToDefaultCon(v,CONSLOT_DEFAULT,slots[added],ITEMLOG_DECOMPOSE)!=errSuccess){
            CItemMgr::GetInstance().DestroyItem(v);break;
        }
    }
    if(added<2||bag->DeleteItemPos(CONSLOT_DEFAULT,p.slot,1,ITEMLOG_DECOMPOSE,0)!=errSuccess){
        for(int i=0;i<added;i++)bag->DeleteItemPos(CONSLOT_DEFAULT,slots[i],amounts[i],ITEMLOG_DECOMPOSE,0);
        reply(text(u8"提炼失败，请检查背包。"));return true;
    }
    handler.DoSaveRole(r,FALSE);
    reply(std::string(text(u8"提炼成功，获得臻淬精华 "))+std::to_string(amounts[0])+text(u8"、特级装备碎片 ")+std::to_string(amounts[1])+text(u8"。<#SO:874000>继续提炼<#SO/>"));
    return true;
}
}


#include "ws_wushuang_spend.inc"
#include "ws_wushuang_stone.inc"

#include "ws_youshu.inc"
#include "ws_peng.inc"
#include "ws_town_service.inc"
