// Default code
#include "stdafx.h"
#include "role.h"
#include "wallet_extension.h"
#include "ws_dragon_runtime.h"
#include <cstdlib>
#include <cstring>
namespace {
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

#include "server_config.h"
#include "level_data.h"
#include "mount_data.h"
#include "refine_data.h"
#include "spirit_data.h"
#include "spell_config.h"
#include "attribute_data.h"
#include "game_world.h"
#include "item_mgr.h"
#include "modifier_tree.h"
#include "message_handler.h"

// Copied code
//#include "stdafx.h"
//#include "role.h"
//#include "item_bag.h"
//#include "item_mgr.h"
//#include "refine_data.h"
//#include "modifier_tree.h"
//#include "game_world.h"

#include "role_db_def_v_3.h"
using namespace ROLE_DB_DEF_V_3;

// Calculate player attributes on login
BOOL CRole::_Load_v_3(const char* pcData, UINT32 dwSize)
{
	INT32 nRetCode = 0;
	ROLE_DB_DATA* pRoleData = (ROLE_DB_DATA*)pcData;
	UINT32 dwRealDataSize = 0;
    UINT32 blocksEnd = 0;

	LOG_PROCESS_ERROR(pcData);
	LOG_PROCESS_ERROR(dwSize >= sizeof(ROLE_DB_DATA));
    LOG_PROCESS_ERROR(pRoleData->dwLen == dwSize);
	LOG_PROCESS_ERROR(pRoleData->dwVersion == 3);
	LOG_PROCESS_ERROR(pRoleData->BlockTable[rbtBase].dwStartOffset == 0);

	dwRealDataSize = pRoleData->dwLen - sizeof(ROLE_DB_DATA);

	// block table
	for (UINT32 i = 0; i < rbtTotal; i++)
	{
		ROLE_DB_DATA_BLOCK* pBlock = &pRoleData->BlockTable[i];

		UINT32 dwBlockSize = pBlock->dwBlockSize;
		LOG_PROCESS_ERROR(pBlock->dwStartOffset <= dwRealDataSize);
        LOG_PROCESS_ERROR(pBlock->dwBlockSize <= dwRealDataSize - pBlock->dwStartOffset);
        if (blocksEnd < pBlock->dwStartOffset + dwBlockSize)
            blocksEnd = pBlock->dwStartOffset + dwBlockSize;
        const char* pcBlockData = &pRoleData->RoleData[pBlock->dwStartOffset];

		if (pBlock->dwBlockSize == 0)
			continue;

		switch (pBlock->btBlockType)
		{
		case rbtBase:
			nRetCode = _LoadBaseData(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtProcessedMails:
			nRetCode = m_ProMails.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtItem:
			nRetCode = m_ItemBag.Load_v_2(pcBlockData, dwBlockSize);    // V2 additional code
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtSpell:
			nRetCode = _LoadSpell_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtQuest:
			nRetCode = m_QuestList.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtReputation:
			nRetCode = m_Reputation.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtSpellSlot:
			nRetCode = _LoadSpellSlot_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtStall:
			nRetCode = m_Stall.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtFriend:
			nRetCode = m_Friend.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtVariable:
			nRetCode = _LoadVariable_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtTitle:
			nRetCode = m_Title.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtAchievement:
			nRetCode = m_AchievementList.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtDungeonRecord:
			nRetCode = _LoadDungeonRecord_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtTeleportPlatform:
			nRetCode = _LoadTeleportPlatform_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtActivatedMount:
			nRetCode = _LoadMount_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtSpirit:
			nRetCode = m_Spirit.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtHero:
			nRetCode = _LoadHero_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtShield:
			nRetCode = m_ShieldList.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtMaster:
			nRetCode = m_Master.OnLoadByGS_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtAura:
			nRetCode = _LoadAura_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtGuild:
			nRetCode = m_Guild.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtMisc:
			nRetCode = _LoadMisc_v_3(pcBlockData, dwBlockSize);    // V3 additional code
            if (dwBlockSize > sizeof(ROLE_DB_MISC_DATA)) {
                const auto* tail=reinterpret_cast<const unsigned char*>(pcBlockData)+sizeof(ROLE_DB_MISC_DATA);
                const unsigned rem=dwBlockSize-sizeof(ROLE_DB_MISC_DATA);
                // Versioned talent tail: old6-slot84B and new7-slot96B coexist.
                // Privilege starts after the actual validated talent format.
                const unsigned talentSize=cqyh::talent::State::BlobSize(tail,rem);
                if(talentSize) { LOG_PROCESS_ERROR(m_WsTalent.Load(tail,talentSize)); }
                if(talentSize&&rem>=talentSize+40) {
                    if (!m_WsPrivilege.Load(tail+talentSize,40))m_WsPrivilege.Reset();
                }else {m_WsPrivilege.Reset();}
                if(talentSize&&rem>talentSize+40) { LOG_PROCESS_ERROR(cqyh::dragon::LoadTail(this,tail,rem,talentSize+40)); }
            }
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtArena:
			nRetCode = m_Arena.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtPet:
			nRetCode = _LoadPet_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtKillNpcQuest:
			nRetCode = m_KillNpcQuest.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtCoolDown:
			nRetCode = _LoadCoolDown_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtCheckIn:
			nRetCode = _LoadCheckIn_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtBlackMarketLimit:
			nRetCode = m_ItemBag.LoadBlackMarketLimit_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtBlackMarketCooldown:
			nRetCode = m_ItemBag.LoadBlackMarketCooldown_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		case rbtGamble:    // Additional code
			nRetCode = m_Gamble.Load_v_1(pcBlockData, dwBlockSize);
			LOG_PROCESS_ERROR(nRetCode);
			break;
		default:
			LOG_PROCESS_ERROR(FALSE);
			break;
		}
	}
	
	m_lootFilter.restore(pcData+sizeof(ROLE_DB_DATA)+blocksEnd,dwRealDataSize-blocksEnd);

	if (m_dwSaveTime <= 1464588376)
	{
		m_Gamble.Clear();
	}

	return TRUE;
Exit0:
	return FALSE;
}

// ========== Copied code begins ==========

// Find function m_pOwner->GetFixRoleCallback()
BOOL CItemBag::Load_v_2(const char* pcData, UINT32 dwSize)
{
	const ROLE_DB_ITEM_DATA* pItemData = (const ROLE_DB_ITEM_DATA*)pcData;
	UINT32 buflen = 0;
	ItemInfo iteminfo;
	Item* item = NULL;
    cqyh::wallet::Extension walletExtra;
    bool hasWalletExtra = false;

	LOG_PROCESS_ERROR(pcData);
	LOG_PROCESS_ERROR(dwSize >= sizeof(ROLE_DB_ITEM_DATA));
    LOG_PROCESS_ERROR(cqyh::wallet::Decode(pcData, dwSize, sizeof(ROLE_DB_ITEM_DATA),
        pItemData->dwItemInfoBufLen, walletExtra, hasWalletExtra));

    if (TraceWalletRole(m_pOwner))
        INF("wallet_trace op=load-input role=%u raw13=%lld old13=%lld block=%u itemBytes=%u",
            m_pOwner->GetObjID(), static_cast<long long>(pItemData->llMoneys[13]),
            static_cast<long long>(m_moneys[13]), dwSize, pItemData->dwItemInfoBufLen);
	Clear();

	memcpy(m_refine_levels, pItemData->wRefineLevels, sizeof(m_refine_levels));

	for (INT32 i = 0; i < static_cast<INT32>(cqyh::wallet::LegacyCount); i++)
	{
		m_moneys[i] = pItemData->llMoneys[i];
		m_moneys_daily_earned[i] = pItemData->nMoneyDailyEarned[i];
		m_moneys_daily_used[i] = pItemData->nMoneyDailyUsed[i];
		m_moneys_weekly_earned[i] = pItemData->nMoneyWeekleEarned[i];
		m_moneys_weekly_used[i] = pItemData->nMoneyWeekleUsed[i];
	}
    if (hasWalletExtra) {
        for (std::size_t n = 0; n < cqyh::wallet::ExtraCount; ++n) {
            const std::size_t i = cqyh::wallet::LegacyCount + n;
            const cqyh::wallet::ExtraMoney& e = walletExtra.money[n];
            m_moneys[i] = e.balance;
            m_moneys_daily_earned[i] = e.dailyEarned;
            m_moneys_daily_used[i] = e.dailyUsed;
            m_moneys_weekly_earned[i] = e.weeklyEarned;
            m_moneys_weekly_used[i] = e.weeklyUsed;
        }
    }
    if (TraceWalletRole(m_pOwner))
        INF("wallet_trace op=load-wallet role=%u value13=%lld", m_pOwner->GetObjID(), static_cast<long long>(m_moneys[13]));
	UpdateMoneyLimits();

	m_use_moneytype01_only = pItemData->byUseMoneytype01Only;
	m_gold_pool = pItemData->nGoldPool;

	m_con_sizes[CONSLOT_DEFAULT] = pItemData->byDefaultSlotSize;
	m_con_sizes[CONSLOT_BANK] = pItemData->byBankSlotSize;
	m_con_sizes[CONSLOT_RESOURCE] = pItemData->byResourceSlotSize;    // Additional code
	
	m_dwWeaponLevelUpStartTime = pItemData->dwWeaponLevelUpStartTime;
	m_nWeaponDur = pItemData->nWeaponDur;
	m_nWeaponPhy = pItemData->nWeaponPhy;
	m_nWeaponMag = pItemData->nWeaponMag;
	m_nWeaponTao = pItemData->nWeaponTao;
	m_byMailNotified = pItemData->byMailNotified;
	m_nExpBottleTimes = pItemData->nExpBottleTimes;

	for (UINT32 i = 0; i < pItemData->dwItemInfoCount; i++)
	{
		LOG_PROCESS_ERROR(buflen < pItemData->dwItemInfoBufLen);
        // Pad the fixed-field legacy reader to keep it inside the item stream.
        char itemBuffer[sizeof(ItemInfo) + 16] = {};
        const UINT32 remaining = pItemData->dwItemInfoBufLen - buflen;
        const UINT32 copied = remaining < sizeof(itemBuffer) ? remaining : static_cast<UINT32>(sizeof(itemBuffer));
        memcpy(itemBuffer, pItemData->acItemInfos + buflen, copied);
        UINT32 this_buflen = iteminfo.Load(itemBuffer);
        LOG_PROCESS_ERROR(this_buflen > 0 && this_buflen <= copied);
		
		buflen += this_buflen;
		
		if (iteminfo.m_byConSlot == CONSLOT_WEAPON_LEVEL_UP)
		{
			LOG_PROCESS_ERROR(iteminfo.m_byItemSlot == 0);
		}
		else
		{
			// Copied code - temporarily disabled
			//if (m_pOwner->GetFixRoleCallback())
			//{
			//	if (iteminfo.m_byConSlot >= CONSLOT_COUNT ||
			//	    iteminfo.m_byItemSlot >= m_con_sizes[iteminfo.m_byConSlot])
			//	{
			//		CRI("delete wrong item %d %d @ (%d, %d)", iteminfo.m_nTemplateID, iteminfo.m_nCurDur,
			//		    iteminfo.m_byConSlot, iteminfo.m_byItemSlot);
			//		
			//		INT32 nItemCount = 0;
			//		const ITEM_DATA* pTemplateData = GetItemData(iteminfo.m_nTemplateID);
			//		LOG_PROCESS_ERROR(pTemplateData);
			//		
			//		if (pTemplateData->m_byDurType != DURTYPE_STACK)
			//			nItemCount = 1;
			//		else
			//			nItemCount = iteminfo.m_nCurDur;
			//		
			//		m_pOwner->GetFixRoleCallback()(m_pOwner->GetServerGroup(), m_pOwner->GetObjID(),
			//			iteminfo.m_llGuid, iteminfo.m_nTemplateID, nItemCount);
			//		continue;
			//	}
			//}
			//else
			//{
			//	LOG_PROCESS_ERROR(iteminfo.m_byConSlot < CONSLOT_COUNT);
			//	LOG_PROCESS_ERROR(iteminfo.m_byItemSlot < m_con_sizes[iteminfo.m_byConSlot]);
			//}

			LOG_PROCESS_ERROR(iteminfo.m_byConSlot < CONSLOT_COUNT);
			LOG_PROCESS_ERROR(iteminfo.m_byItemSlot < m_con_sizes[iteminfo.m_byConSlot]);
		}

		//item = CItemMgr::GetInstance().LoadItem(iteminfo, __FILE__, __LINE__);
		item = CItemMgr::GetInstance().LoadItem(iteminfo);
		if (item == NULL)
		{
			CRI("LoadItem Failed: RoleID:%u, GUID:%I64u, TemplateID:%d, Dur:%d", m_pOwner->GetObjID(), iteminfo.m_llGuid, iteminfo.m_nTemplateID, iteminfo.m_nCurDur);
            // Reject a partial inventory. The wait-for-role-data failure path unlocks without saving.
            if (CGameWorld::GetInstance().FindItem(iteminfo.m_llGuid))
            {
                CRI("Role load blocked: item GUID conflict role=%u guid=%I64u template=%d container=%u slot=%u",
                    m_pOwner->GetObjID(), iteminfo.m_llGuid, iteminfo.m_nTemplateID,
                    unsigned(iteminfo.m_byConSlot), unsigned(iteminfo.m_byItemSlot));
                return FALSE;
            }
			continue;
		}

		if (iteminfo.m_byConSlot == CONSLOT_WEAPON_LEVEL_UP)
		{
			LOG_PROCESS_ERROR(m_WeaponItem == NULL);
			m_WeaponItem = item;
		}
		else
		{
			m_cons[iteminfo.m_byConSlot].insert(Container::value_type(iteminfo.m_byItemSlot, item));
			if ((iteminfo.m_byConSlot == CONSLOT_EQUIPPED || (iteminfo.m_byConSlot==CONSLOT_RECOVER && item->m_pTemplate->m_byType==ITEMTYPE_EQUIP && GetWargear()==item)) && iteminfo.m_nCurDur > 0)
				item->OnEquip(m_pOwner, iteminfo.m_byConSlot==CONSLOT_RECOVER?0:EquipmentRefineLevel(iteminfo.m_byItemSlot), m_pOwner->GetClass(), iteminfo.m_byConSlot==CONSLOT_RECOVER?NES_WARGEAR:iteminfo.m_byItemSlot);
		}
	}

    if (TraceWalletRole(m_pOwner))
        INF("wallet_trace op=load-items role=%u value13=%lld", m_pOwner->GetObjID(), static_cast<long long>(m_moneys[13]));
	LOG_PROCESS_ERROR(buflen == pItemData->dwItemInfoBufLen);

	//Calculate enhancement-activated attributes
	{
		const REFINE_ATTR_DATA* cur_data = NULL;
		UINT16 cur_min_level = MAX_REFINE_LEVEL;
		for (INT32 i = 0; i < NES_TOTAL; i++)
		{
			if (m_refine_levels[i] < cur_min_level)
				cur_min_level = m_refine_levels[i];
		}

		// Temporarily disabled
		cur_data = CDataManager<REFINE_ATTR_DATA>::GetInstance().GetData(REFINE_ATTR_DATA::MakeKey(cur_min_level, m_pOwner->GetClass(), NES_TOTAL));
		if (cur_data)
		{
			for (INT32 i = 0; i < cur_data->m_nNodeCount; i++)
				CModifierTree::GetInstance().RollBackExtraNode(cur_data->m_pAttrData[i]->m_nNodeID, m_pOwner, NULL);
		}
	}
	
	// Magic blood stone, recovery item
	{
		// Temporarily disabled
		//Item* RecoverItem = GetItem(CONSLOT_RECOVER, 0);
		//if (RecoverItem && RecoverItem->m_pTemplate->m_nTemplateID >= 2800265 && RecoverItem->m_pTemplate->m_nTemplateID <= 2800272)
		//{
		//	const ATTRIBUTE_DATA* attr_data = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(2001 + 10 * (RecoverItem->m_pTemplate->m_nTemplateID - 2800265));
		//	LOG_PROCESS_ERROR(attr_data);
		//	CModifierTree::GetInstance().ApplyExtraNode(attr_data->m_NodeID, m_pOwner, NULL);
		//	
		//	attr_data = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(4001 + 10 * (RecoverItem->m_pTemplate->m_nTemplateID - 2800265));
		//	LOG_PROCESS_ERROR(attr_data);
		//	CModifierTree::GetInstance().ApplyExtraNode(attr_data->m_NodeID, m_pOwner, NULL);
		//	
		//	attr_data = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(6001 + 10 * (RecoverItem->m_pTemplate->m_nTemplateID - 2800265));
		//	LOG_PROCESS_ERROR(attr_data);
		//	CModifierTree::GetInstance().ApplyExtraNode(attr_data->m_NodeID, m_pOwner, NULL);
		//}
	}

	CheckWeight();

    if (TraceWalletRole(m_pOwner))
        INF("wallet_trace op=load-done role=%u value13=%lld", m_pOwner->GetObjID(), static_cast<long long>(m_moneys[13]));
	return TRUE;

Exit0:
	return FALSE;
}

BOOL CRole::_LoadMisc_v_3(const char* pcData, UINT32 dwSize)
{
	const ROLE_DB_MISC_DATA* pcMiscData = (const ROLE_DB_MISC_DATA*)pcData;

	m_nExp = pcMiscData->nExp;
	m_nExtraExp = pcMiscData->nExtraExp;
	m_nExpToday = pcMiscData->nExpToday;

	m_nActivity = pcMiscData->nActivity;
	m_nActivityReward = pcMiscData->nActivityReward;

	m_dwTeamID = 0;
	if (pcMiscData->dwTeamID > 0)
	{
		CTeamInGS* pstTeam = CGameWorld::GetInstance().FindTeam(pcMiscData->dwTeamID);
		
		if (pstTeam)
		{
			for (INT32 i = 0; i < pstTeam->GetMaxMemberCount(); ++i)
			{
				if (pstTeam->GetMemberTable(i).dwRoleID == m_dwObjID)
				{
					m_dwTeamID = pcMiscData->dwTeamID;
					
					if (pstTeam->GetCreateTime() > m_dwSaveTime)
						INF(">>> time error: [tid: %u][rid: %u][ct: %u][st: %u]", pcMiscData->dwTeamID, m_dwObjID, pstTeam->GetCreateTime(), m_dwSaveTime);
					else
						INF(">>> done.");
					break;
				}
			}
		}
	}

	m_nPkMode = pcMiscData->byPkMode;
	m_dwPkValue = pcMiscData->dwPkValue;
	memcpy(m_dwVIPTime, pcMiscData->dwVIPTime, sizeof(m_dwVIPTime));
	m_nCurrentHp = pcMiscData->nCurrentHp;
	m_nCurrentMp = pcMiscData->nCurrentMp;

	m_dwLastCasterID = pcMiscData->dwLastCasterID;
	m_nKilledByPlayer = pcMiscData->nKilledByPlayer;

	{
		// Temporarily use default code
		INT32 nTimeDiff = (INT32)pcMiscData->dwNextFreeReviveTime - (INT32)CGameWorld::GetInstance().GetGameTime();
		m_nNextFreeReviveFrm = nTimeDiff * GAME_FPS + CGameWorld::GetInstance().GetGameFrame();

		// Temporarily disabled
		//m_dwNextFreeReviveTime = pcMiscData->dwNextFreeReviveTime;
	}

	{
		INT32 nTimeDiff = (INT32)pcMiscData->dwNextResetKilledByPlayerTime - (INT32)CGameWorld::GetInstance().GetGameTime();
		m_nNextResetKilledTimesByPlayerFrm = nTimeDiff * GAME_FPS + CGameWorld::GetInstance().GetGameFrame();
	}

	m_nGMLevel = pcMiscData->byGMLevel;
	//if (strncmp(m_szUserName, g_ServerConfig.Common.szSuperGMUserName, USER_NAME_LEN) == 0)
	//	m_nGMLevel = MAX_GM_LEVEL;

	m_dwLastDailyRefreshTime = pcMiscData->dwLastDailyRefreshTime;
    if (pcMiscData->nDailyOnlineTime >= 0 && pcMiscData->nDailyOnlineTime <= 86400)
        m_dailySeconds = pcMiscData->nDailyOnlineTime;
	m_dwLastWeeklyRefreshTime = pcMiscData->dwLastWeeklyRefreshTime;
	m_dwLastLineSceneTempID = pcMiscData->dwLastLineSceneTempID;
	m_dwLastLineSceneID = pcMiscData->dwLastLineSceneID;
	m_dwTotalExerciseTime = pcMiscData->dwTotalExerciseTime;
	m_dwStartExerciseTime = pcMiscData->dwStartExerciseTime;

	if (pcMiscData->cAntiCheatLevel < MAX_ROLE_ANTI_CHEAT_LEVEL)
		m_nAntiCheatLevel = pcMiscData->cAntiCheatLevel;
	else
		m_nAntiCheatLevel = 0;

	m_nAntiCheatPunishLevel = pcMiscData->cAntiCheatPunishLevel;
	m_nJigsawRemainTime = pcMiscData->nRemainJigsawTime;
	//	m_dwJigsawTimeoutTime = pcMiscData->dwJigsawTimeoutTime;
	m_dwJigsawSn = pcMiscData->dwJigsawSn;

	if (m_nJigsawRemainTime <= 0)
		StartAntiCheat();
	
	// Temporarily disabled
	/*
	m_dwChatRecoverTime = pcMiscData->dwChatRecoverTime;
	m_nChatFoulTimes = pcMiscData->nChatFoulTimes;
	
	if (pcMiscData->dwPunishExpTime == 0)
		m_dwPunishExpTime = 0;
	else
		m_dwPunishExpTime = CGameWorld::GetInstance().GetGameTime() + pcMiscData->dwPunishExpTime;
	
	m_nGpkAuthLostCount = pcMiscData->byGpkAuthLostCount;
	m_nGpkKickCount = pcMiscData->byGpkAuthLostKickCount;
	
	m_Guild.DB_SetGuild(pcMiscData->dwTempGuildID);
	m_dwLastGetJigsawExpTime = pcMiscData->dwLastGetJigsawExpTime;
	
	m_nDailyOnlineTime = pcMiscData->nDailyOnlineTime;
	m_dwPKProtect = pcMiscData->dwPKProtect;
	*/

	// Additional code
	m_dwGameTimeCard = pcMiscData->dwGameTimeCard;
	m_nRuneNormal_Warrior   = pcMiscData->nRuneNormal_Warrior;
	m_nRuneNormal_Mage      = pcMiscData->nRuneNormal_Mage;
	m_nRuneNormal_Taoist    = pcMiscData->nRuneNormal_Taoist;
	m_nRuneAdvanced_Warrior = pcMiscData->nRuneAdvanced_Warrior;
	m_nRuneAdvanced_Mage    = pcMiscData->nRuneAdvanced_Mage;
	m_nRuneAdvanced_Taoist  = pcMiscData->nRuneAdvanced_Taoist;
	m_nLuckRootCount        = pcMiscData->nLuckRootCount;



	return TRUE;
}


// ========== Copied code ends ==========

