#include "stdafx.h"
#include "item.h" // Exact installed core80-byte v4 header during cumulative builds.
#include "ws_island_faction.h"
#include <algorithm>
#include <array>
#include <iterator>
#include "quest_list.h"
#include "ws_story_policy.h"

#include <list>
#include <time.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <tuple>
#include <vector>

#include "id_def.h"
#include "error_def.h"
#include "npc_data.h"
#include "spell_config.h"
#include "game_world.h"
#include "item_bag.h"
#include "message_handler.h"
#include "ws_starter_weapon.h"
#include "statistic.h"
#include "script_mgr.h"
#include "game_world.h"
#include "zone_def.h"
#include "ws_quest_locations.h"
#include "ws_quest_reward_bindings.h"
#include "ws_first_wing_quest.h"
#include "grid_def.h"
#include "variable_def.h"
#include "circle_quest_data.h"
#include "circle_quest_mgr.h"
#include "daily_quest_mgr.h"
#include "server_config.h"

namespace {
// Exact current-Green emergency entries already backed by the native area
// accept/automatic-completion path. Merely killing a monster, accepting or
// abandoning a task never increments this daily guide objective.
constexpr int WsEmergencyGuideQuest=10000100,WsEmergencyGuideProgress=1191;
// Only a real post-update1684 submission selects the new split branch. Never
// infer a new completion or change old one-time completion/reward history.
constexpr int WsDg01VersionVariable=2031,WsDg01CurrentVersion=1;
constexpr bool WsDg01Quest(int id){return id>=1680&&id<=1687;}
constexpr int WsEmergencyGuideSources[]={2086,2087,2091,2095,2096,2097,2101,2102,2104,2105,2106,2107,2108,2116,2117,2118,2119,2120,2123,2124,2125,2126,2127,2129,2130,2133,2134,2135,2136,2137,2138,2140,2141,2142,2143,2144,2145,2146,2147,2148,2149,2150,2151,2152,2153,2154,2155,2156,2157,2158,2159,2160,2161,2162,2164,2165,2166,2167,2168,2169,2170,2171,2172,2173,2174};
constexpr bool WsEmergencyGuideSource(int quest){
    for(int id:WsEmergencyGuideSources)if(id==quest)return true;
    return false;
}
// A separately versioned table avoids changing the layout of cached quest records.
using BoundRewardKey = std::tuple<INT32, bool, INT32>;
std::map<BoundRewardKey, INT32> s_wsBoundQuestRewards;

// Generated from the installed Green quest catalog; no global quest rules change.
struct WsHuntPolicy { int quest, startMap, finishMap, next; std::array<int,4> objectiveMaps; };
constexpr WsHuntPolicy WsHuntQuests[] = {
    {1680, 0, 201, 1681, {0, 0, 0, 0}},
    {1681, 0, 0, 1682, {201, 0, 0, 0}},
    {1682, 0, 201, 0, {0, 0, 0, 0}},
    {1683, 201, 0, 1684, {157, 0, 0, 0}},
    {1684, 0, 201, 1686, {0, 0, 0, 0}},
    {1685, 203, 203, 0, {0, 0, 0, 0}},
    {1686, 0, 147, 1651, {0, 0, 0, 0}},
    {1687, 201, 0, 0, {0, 0, 0, 0}},
    {1899, 143, 143, 0, {0, 0, 0, 0}},
    {1900, 143, 143, 0, {0, 0, 0, 0}},
    {1901, 143, 0, 1902, {145, 0, 0, 0}},
    {1902, 143, 0, 1903, {145, 0, 0, 0}},
    {1903, 143, 0, 1904, {147, 0, 0, 0}},
    {1904, 143, 0, 1905, {144, 0, 0, 0}},
    {1905, 143, 0, 1906, {144, 144, 0, 0}},
    {1906, 143, 0, 1907, {154, 154, 0, 0}},
    {1907, 143, 0, 1899, {154, 0, 0, 0}},
    {1908, 143, 0, 1909, {146, 0, 0, 0}},
    {1909, 143, 0, 1910, {155, 0, 0, 0}},
    {1910, 143, 0, 1911, {220, 0, 0, 0}},
    {1911, 143, 0, 1912, {155, 0, 0, 0}},
    {1912, 143, 0, 1913, {155, 0, 0, 0}},
    {1913, 143, 0, 1914, {148, 0, 0, 0}},
    {1914, 143, 0, 1915, {148, 0, 0, 0}},
    {1915, 143, 0, 1916, {157, 0, 0, 0}},
    {1916, 143, 0, 1917, {157, 0, 0, 0}},
    {1917, 143, 0, 1918, {157, 0, 0, 0}},
    {1918, 143, 0, 1919, {149, 0, 0, 0}},
    {1919, 143, 0, 1920, {149, 0, 0, 0}},
    {1920, 143, 0, 1921, {149, 0, 0, 0}},
    {1921, 143, 0, 1922, {149, 0, 0, 0}},
    {1922, 143, 0, 1923, {159, 0, 0, 0}},
    {1923, 143, 0, 1924, {159, 0, 0, 0}},
    {1924, 143, 0, 1925, {180, 0, 0, 0}},
    {1925, 143, 0, 1926, {180, 0, 0, 0}},
    {1926, 143, 0, 1927, {167, 167, 0, 0}},
    {1927, 143, 0, 1928, {168, 168, 0, 0}},
    {1928, 143, 0, 1929, {168, 168, 0, 0}},
    {1929, 143, 0, 1930, {168, 168, 0, 0}},
    {1930, 143, 0, 1931, {169, 0, 0, 0}},
    {1931, 143, 0, 1932, {170, 0, 0, 0}},
    {1932, 143, 0, 0, {170, 0, 0, 0}},
    {1933, 143, 0, 1934, {93, 93, 0, 0}},
    {1934, 143, 0, 1935, {93, 93, 0, 0}},
    {1935, 143, 0, 1936, {93, 93, 0, 0}},
    {1936, 143, 0, 1937, {102, 102, 0, 0}},
    {1937, 143, 0, 1938, {102, 102, 0, 0}},
    {1938, 143, 0, 1939, {123, 0, 0, 0}},
    {1939, 143, 0, 1940, {123, 0, 0, 0}},
    {1940, 143, 0, 1941, {123, 0, 0, 0}},
    {1941, 143, 0, 1942, {123, 0, 0, 0}},
    {1942, 143, 0, 1943, {123, 0, 0, 0}},
    {1943, 143, 0, 1944, {123, 0, 0, 0}},
    {1944, 143, 0, 1945, {124, 0, 0, 0}},
    {1945, 143, 0, 1946, {187, 0, 0, 0}},
    {1946, 143, 0, 1947, {187, 0, 0, 0}},
    {1947, 143, 0, 1948, {188, 0, 0, 0}},
    {1948, 143, 0, 1949, {188, 0, 0, 0}},
    {1949, 143, 0, 0, {195, 0, 0, 0}},
    {1950, 143, 0, 1951, {231, 0, 0, 0}},
    {1951, 143, 0, 0, {231, 0, 0, 0}},
    {1952, 143, 0, 1953, {51, 0, 0, 0}},
    {1953, 143, 0, 1954, {51, 0, 0, 0}},
    {1954, 143, 0, 0, {60, 0, 0, 0}},
    {1997, 143, 143, 0, {0, 0, 0, 0}},
    {1998, 143, 143, 0, {0, 0, 0, 0}},
    {1999, 0, 143, 0, {0, 0, 0, 0}},
    {2006, 147, 156, 0, {0, 0, 0, 0}},
    {2007, 156, 147, 0, {0, 0, 0, 0}},
    {2008, 147, 147, 0, {0, 0, 0, 0}},
    {2020, 102, 102, 0, {0, 0, 0, 0}},
    {2021, 102, 102, 0, {0, 0, 0, 0}},
    {2022, 102, 102, 0, {0, 0, 0, 0}},
    {2023, 102, 102, 0, {124, 0, 0, 0}},
    {2024, 102, 102, 0, {0, 0, 0, 0}},
    {2025, 102, 102, 0, {0, 0, 0, 0}},
    {2026, 102, 102, 0, {0, 0, 0, 0}},
    {2027, 102, 50, 0, {0, 0, 0, 0}},
    {2028, 50, 50, 0, {51, 56, 60, 0}},
    {2029, 50, 50, 0, {0, 0, 0, 0}},
    {10000095, 0, 231, 0, {231, 231, 231, 0}},
    {10000096, 0, 231, 0, {231, 0, 0, 0}},
    {10000097, 0, 231, 0, {231, 0, 0, 0}},
    {10000098, 0, 231, 0, {231, 0, 0, 0}},
    {10000099, 0, 231, 0, {187, 187, 187, 0}},
    {10000140, 102, 102, 0, {133, 0, 0, 0}},
    {10000160, 114, 114, 0, {115, 0, 0, 0}},
    {10000161, 0, 102, 0, {0, 0, 0, 0}},
    {10000162, 0, 102, 0, {113, 0, 0, 0}},
    {10000163, 0, 102, 0, {114, 0, 0, 0}},
    {10000164, 0, 102, 0, {113, 0, 0, 0}},
    {10000165, 0, 102, 0, {113, 0, 0, 0}},
    {10000166, 0, 102, 0, {114, 0, 0, 0}},
    {10000167, 0, 102, 0, {114, 114, 0, 0}},
    {10000168, 0, 102, 0, {0, 0, 0, 0}},
    {10000169, 0, 102, 0, {0, 0, 0, 0}},
    {10000170, 116, 116, 0, {119, 0, 0, 0}},
    {10000175, 0, 102, 0, {118, 0, 0, 0}},
    {10000176, 0, 102, 0, {118, 0, 0, 0}},
    {10000177, 0, 102, 0, {117, 0, 0, 0}},
    {10000178, 0, 102, 0, {0, 0, 0, 0}},
    {10000179, 0, 102, 0, {0, 0, 0, 0}},
    {10000212, 147, 147, 0, {168, 0, 0, 0}},
    {10000213, 147, 147, 0, {0, 0, 0, 0}},
    {10000214, 147, 147, 0, {223, 0, 0, 0}},
    {10000215, 147, 147, 0, {0, 0, 0, 0}},
    {10000216, 147, 147, 0, {224, 0, 0, 0}},
    {10000217, 147, 147, 0, {0, 0, 0, 0}},
    {10000218, 147, 147, 0, {225, 0, 0, 0}},
    {10000219, 147, 147, 0, {0, 0, 0, 0}},
    {10000234, 108, 108, 0, {108, 0, 0, 0}},
    {10000235, 147, 147, 0, {226, 0, 0, 0}},
    {10000236, 147, 147, 0, {0, 0, 0, 0}},
    {10000237, 104, 104, 0, {0, 0, 0, 0}},
    {10000238, 104, 104, 0, {0, 0, 0, 0}},
    {10000277, 109, 109, 0, {134, 0, 0, 0}},
};
constexpr const WsHuntPolicy* WsHunt(int quest)
{
    const auto* found=std::lower_bound(std::begin(WsHuntQuests),std::end(WsHuntQuests),quest,
        [](const WsHuntPolicy& row,int id) { return row.quest<id; });
    return found!=std::end(WsHuntQuests) && found->quest==quest ? found : nullptr;
}

// These optional public guides have verified spawns in multiple public cities.
// Their exact NPC identity and native interaction distance remain mandatory.
constexpr int WsScholarDailyTier(int quest) { switch(quest) {
case 10000212: case 10000213: return 0;
case 10000214: case 10000215: return 1;
case 10000216: case 10000217: return 2;
case 10000218: case 10000219: return 3;
case 10000235: case 10000236: return 4;
default:return -1;}}
template<class Role> int WsScholarAcceptGate(Role* role,int quest) {const int tier=WsScholarDailyTier(quest);if(tier<0)return errSuccess;if(role->GetLevel()<35+tier*5)return errQuestLevel;int active=-1;for(int i=0;i<6;++i)if(role->GetWsTalent().State().Get(i).level>0)active=i;return active==tier?errSuccess:errQuestNotCompletePreQuest;}
#include "ws_quest_npc_routes.inc"
constexpr int WsPublicQuestGuide(int quest) {
    if(WsScholarDailyTier(quest)>=0)return 6493;
    // Independent authored 59-quest hunter catalog. Map-policy membership
    // also includes awakening, dragon and island quests; it is not a kind.
    if ((quest>=1899 && quest<=1954) || (quest>=1997 && quest<=1999)) return 6999;
    switch (quest) {
    case 2011: return 6574;
    case 2012: return 6575;
    case 10000101: case 10000102: return 6988;
    default: return 0;
    }
}
bool ShouldBindWsQuestReward(INT32 quest, bool selected, INT32 slot, INT32 item)
{
    const auto entry = s_wsBoundQuestRewards.find({quest, selected, slot});
    return entry != s_wsBoundQuestRewards.end() && entry->second == item;
}
}

bool LoadWsQuestRewardBindings(const char* settingPath)
{
    const auto path = std::filesystem::path(settingPath) / "ws_quest_reward_bindings.txt";
    std::error_code error;
    if (!std::filesystem::exists(path, error))
    {
        if (error)
            return false;
        s_wsBoundQuestRewards.clear();
        return true;
    }

    std::ifstream file(path);
    if (!file)
        return false;

    std::map<BoundRewardKey, INT32> bindings;
    std::string line;
    for (unsigned lineNumber = 1; std::getline(file, line); ++lineNumber)
    {
        if (line.empty() || line[0] == '#')
            continue;
        INT32 questId = 0, selected = 0, slot = 0, item = 0;
        std::string extra;
        std::istringstream values(line);
        if (!(values >> questId >> selected >> slot >> item) || values >> extra || questId <= 0 ||
            (selected != 0 && selected != 1) || slot < 0 ||
            slot >= (selected ? MAX_SELECTABLE_REWARD_COUNT : MAX_REWARD_PER_QUEST) || item <= 0)
        {
            CRI("Invalid bound quest reward at line %u", lineNumber);
            return false;
        }
        const auto* quest = CDataManager<QUEST_DATA>::GetInstance().GetData(questId);
        if (!quest || (selected ? quest->stRewardData.vecSelectableAwardItemID[slot] :
                                 quest->stRewardData.vecAwardItemID[slot]) != item ||
            !bindings.emplace(BoundRewardKey{questId, selected == 1, slot}, item).second)
        {
            CRI("Bound quest reward does not match current quest %d at line %u", questId, lineNumber);
            return false;
        }
    }
    if (file.bad())
        return false;

    INF("Loaded %u bound quest rewards", static_cast<unsigned>(bindings.size()));
    s_wsBoundQuestRewards.swap(bindings);
    return true;
}

CQuestList::CQuestList()
{
	m_pOwner = NULL;

	m_dwRepeatQuestScanTime = 0;

	memset(m_byNormalQuest, 0, sizeof(m_byNormalQuest));
	memset(m_byRepeatQuest, 0, sizeof(m_byRepeatQuest));

	m_GroupMutex = 0;
	memset(m_stCircleQuest, 0, sizeof(m_stCircleQuest));

	m_nRewardIndex = 0;				
	m_qwRewardQuest = 0;
	m_qwRewardAccepted = 0;							
	m_qwRewardCompleted = 0;						
	m_dwRewardBoughtTime = 0;							
	m_dwRewardQuestBrushCDTime = 0;
	m_nRewardCompleteCount = 0;
	m_nRewardQuestRemainCompleteTime = 0;
	m_nDailyRewwardBoughtTime = 0;

	m_bRecodeKillPlayer = FALSE;
	m_nItemRecycleVarIndex = 0;

	m_dwCircleIndex = 0;

	m_nCompleteEmergencyQuestCount = 0;
	m_dwLastCompleteEmergencyQuestTime = 0;
}

CQuestList::~CQuestList()
{
	UnInit();
}

BOOL CQuestList::Init(CRole* pOwner)
{
	INT32 nRetCode = 0;

	LOG_PROCESS_ERROR(pOwner);

	memset(m_byNormalQuest, 0, sizeof(m_byNormalQuest));
	memset(m_byRepeatQuest, 0, sizeof(m_byRepeatQuest));
	m_AcceptedNormalQuestList.clear();
	m_AcceptedEmergencyQuestList.clear();

	m_dwRepeatQuestScanTime = 0;
	m_pOwner = pOwner;

	m_GroupMutex = 0;
	memset(m_stCircleQuest, 0, sizeof(m_stCircleQuest));

	m_nRewardIndex = 0;								
	m_qwRewardQuest = 0;
	m_qwRewardAccepted = 0;
	m_qwRewardCompleted = 0;
	m_dwRewardBoughtTime = 0;
	m_dwRewardQuestBrushCDTime = 0;
	m_nRewardCompleteCount = 0;
	m_nRewardQuestRemainCompleteTime = 0;
	m_nDailyRewwardBoughtTime = 0;

	m_nItemRecycleVarIndex = 0;

	m_dwCircleIndex = 0;

	m_nCompleteEmergencyQuestCount = 0;
	m_dwLastCompleteEmergencyQuestTime = 0;

	return TRUE;
Exit0:
	return FALSE;
}

BOOL CQuestList::UnInit(void)
{
	INT32 nRetCode = 0;

	m_pOwner = NULL;

	return TRUE;
}

/***************************** normal quest *******************************************/

INT32 CQuestList::CanAccept(INT32 nQuestID, INT32 nAcceptType, INT32 nSrcID)
{
    const QUEST_DATA* pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(nQuestID);
    LOG_PROCESS_ERROR(pQuestData);

    return CanAccept(pQuestData, nAcceptType, nSrcID);

Exit0:
    return errUnknownError;
}

INT32 CQuestList::CanAccept(const QUEST_DATA* pQuestData, INT32 nAcceptType, INT32 nSrcID)
{
	INT32 nRetCode = 0;
	INT32 nResult = errUnknownError;
	time_t llCurrentTime = (time_t)CGameWorld::GetInstance().GetGameTime();
    const tm_ex& rcLocalTime = CGameWorld::GetInstance().GetLocalTime();

	LOG_PROCESS_ERROR(pQuestData);
	LOG_PROCESS_ERROR(m_pOwner);

    if(pQuestData->nQuestID==WsEmergencyGuideQuest)m_pOwner->TryDailyRefresh();

    nRetCode=WsScholarAcceptGate(m_pOwner,pQuestData->nQuestID);
    PROCESS_ERROR_RET_CODE(nRetCode==errSuccess,nRetCode);

	PROCESS_ERROR_RET_CODE(GetAcceptedQuest(pQuestData->nQuestID) == NULL, errQuestAlreadyAccepted);
#ifndef _ROBOT
    PROCESS_ERROR_RET_CODE(cqyh::island_faction::CanAcceptDaily(m_pOwner,pQuestData->nQuestID),errQuestLimitVar);
#endif

	if (!_IsEmergencyQuest(pQuestData->nQuestID))
	{
		PROCESS_ERROR_RET_CODE(m_AcceptedNormalQuestList.size() < MAX_ACCEPTED_NORMAL_QUEST_COUNT, errQuestLogFull);
	}

	if (pQuestData->nQuestID >= 0 && pQuestData->nQuestID < MAX_NORMAL_QUEST_COUNT)
	{
		LOG_PROCESS_ERROR(pQuestData->nMaxCompletedCount == 1);
		PROCESS_ERROR_RET_CODE(!IsQuestCompleted(pQuestData->nQuestID), errQuestAlreadyCompleted);
	}
	else if (cqyh::quests::FindExtendedMilestone(pQuestData->nQuestID))
	{
		PROCESS_ERROR_RET_CODE(!IsQuestCompleted(pQuestData->nQuestID), errQuestAlreadyCompleted);
	}
	else if (pQuestData->nQuestID >= REPEAT_QUEST_START_ID && pQuestData->nQuestID < REPEAT_QUEST_START_ID + MAX_REPEAT_QUEST_COUNT)
	{
		LOG_PROCESS_ERROR_RET_CODE(m_byRepeatQuest[pQuestData->nQuestID - REPEAT_QUEST_START_ID] < pQuestData->nMaxCompletedCount, errQuestAlreadyCompleted);
	}
	else if (pQuestData->nQuestID >= CIRCLE_QUEST_START_ID && pQuestData->nQuestID < CIRCLE_QUEST_START_ID + MAX_CIRCLE_QUEST_COUNT)
	{
		const CIRCLE_QUEST_DATA *pCircleQuestData = NULL; 

		LOG_PROCESS_ERROR((pQuestData->nCircleID > 0) &&(pQuestData->nCircleID < MAX_CIRCLE_QUEST_COUNT));

		pCircleQuestData =  CDataManager<CIRCLE_QUEST_DATA>::GetInstance().GetData(MAKE_CIRCLE_QUEST_KEY(pQuestData->nCircleID, 
			(m_stCircleQuest[pQuestData->nCircleID-1].nCompleteCount+1), m_pOwner->GetLevel()));
		LOG_PROCESS_ERROR_RET_CODE(pCircleQuestData, errQuestCircleDailyComplete);			// If not found, today’s cycle limit has been reached

		LOG_PROCESS_ERROR(pQuestData->nQuestID == m_stCircleQuest[pQuestData->nCircleID-1].nQuestID);
		LOG_PROCESS_ERROR(m_stCircleQuest[pQuestData->nCircleID-1].nCompleteCount < pCircleQuestData->nMaxCirclePerDay);
		LOG_PROCESS_ERROR(m_stCircleQuest[pQuestData->nCircleID-1].nCircleNumber < pCircleQuestData->nMaxQuestPerNum);
	}
	else if (pQuestData->nQuestID >= REWARD_QUEST_START_ID && pQuestData->nQuestID < REWARD_QUEST_START_ID + MAX_REWARD_QUEST_COUNT)
	{
		INT32 nIndex = CDailyQuestMgr::GetInstance().GetIndexByQuestID(m_nRewardIndex, pQuestData->nQuestID);
		LOG_PROCESS_ERROR(nIndex != -1);

		LOG_PROCESS_ERROR((m_qwRewardQuest & ((UINT64)1<<nIndex)));
		LOG_PROCESS_ERROR((m_qwRewardAccepted & ((UINT64)1<<nIndex)) == 0);
		LOG_PROCESS_ERROR((m_qwRewardCompleted & ((UINT64)1<<nIndex)) == 0);

		PROCESS_ERROR_RET_CODE((m_dwRewardBoughtTime + m_nRewardQuestRemainCompleteTime) > 0, errQuestDailyCompleteTimeOut);	
		PROCESS_ERROR_RET_CODE(_GetAcceptedRewardQuestCount() < (m_dwRewardBoughtTime + m_nRewardQuestRemainCompleteTime), errQuestDailyCompleteTimeOut);
		PROCESS_ERROR_RET_CODE(m_nRewardCompleteCount < MAX_REWARD_QUEST_DAILY_COMPLETE_TIME, errQuestRewardQuestComplete);
	}
	else if (pQuestData->nQuestID >= EMERGENCY_QUEST_START_ID && pQuestData->nQuestID < EMERGENCY_QUEST_START_ID + MAX_EMERGENCY_QUEST_COUNT)
	{
		// donothing
	}
	else
	{
		LOG_PROCESS_ERROR(FALSE);
	}

	// Any value that is not a player class (the data uses QUEST_ANY_CLASS = 8, as in the 1.05 tables) means no class restriction.
	if (pQuestData->nClassLimit >= clsPlayerBegin && pQuestData->nClassLimit < clsPlayerEnd)
	{
		PROCESS_ERROR_RET_CODE(m_pOwner->GetClass() == pQuestData->nClassLimit, errQuestClass);
	}

	if (pQuestData->nSexLimit != cstInvalid)
	{
		PROCESS_ERROR_RET_CODE(m_pOwner->GetSex() == pQuestData->nSexLimit, errQuestSex);
	}

	if (pQuestData->nRelationLimit != qrtInvalid)
	{
		switch (pQuestData->nRelationLimit)
		{
		case qrtMaster:
			{
				LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetMaster().GetTeacherID() != INVALID_OBJECT_ID, errQuestNoMaster);
			}
			break;
		case qrtDisciple:
			break;
		case qrtHusband:
			break;
		case qrtWife:
			break;
		case qrtGuildLeader:
			break;
		case qrtGuildMember:
			break;
		case qrtTeamMaster:
			{
				nRetCode = m_pOwner->HasMasterRelationshipInTeam();
				PROCESS_ERROR_RET_CODE(nRetCode, errQuestNoMaster);
			}
			break;
		case qrtTeamHusband:
			break;
		case qrtTeamGuild:
			break;
		default:
			LOG_PROCESS_ERROR(FALSE);
			break;
		}
	}

    {
    const bool wsDgLegacy = IsQuestCompleted(1684) && m_pOwner->GetVariable(WsDg01VersionVariable)==0;
    // The old1684 already rewarded arrival at this exact area. Do not offer
    // its newly split1687 reward again, and preserve the old1685 eligibility.
    if(pQuestData->nQuestID==1687 && (wsDgLegacy || IsQuestCompleted(1685)))return errQuestAlreadyCompleted;
    if (pQuestData->nPreQuestID1 != INVALID_OBJECT_ID)
    {
        const bool legacyEpic=pQuestData->nQuestID==1685 && pQuestData->nPreQuestID1==1687 && wsDgLegacy;
        PROCESS_ERROR_RET_CODE(legacyEpic || IsQuestCompleted(pQuestData->nPreQuestID1), errQuestNotCompletePreQuest);
    }
    }

	if (pQuestData->nPreQuestID2 != INVALID_OBJECT_ID)
	{
		PROCESS_ERROR_RET_CODE(IsQuestCompleted(pQuestData->nPreQuestID2), errQuestNotCompletePreQuest);
	}

	// The legacy quest reader does not retain StartNPCMap for NPC-less offers.
	{
		const auto* milestone=cqyh::quests::FindExtendedMilestone(pQuestData->nQuestID);
        const auto* hunt=WsHunt(pQuestData->nQuestID);
		const INT32 startScene = pQuestData->nQuestID == 10000141 ? 102 :
			pQuestData->nQuestID == 10000142 ? 124 :
			milestone ? milestone->startMap :
            (hunt && nAcceptType==qatNpc ? hunt->startMap : cqyh::quests::GuideMap(pQuestData->nQuestID));
        const int publicGuide=WsPublicQuestGuide(pQuestData->nQuestID);
        // Prefer the actual nearby NPC over a navigation map. For offers
        // without an NPC, keep the existing scene and event requirements.
        if (publicGuide && nAcceptType==qatNpc) {
            PROCESS_ERROR_RET_CODE(CheckNpc(publicGuide,qatNpc), errQuestNpcTooFar);
        }
        else if (startScene != 0 && (nAcceptType != qatNpc || pQuestData->nStartNpcID == INVALID_OBJECT_ID))
			PROCESS_ERROR_RET_CODE(m_pOwner->GetScene() &&
				m_pOwner->GetScene()->GetSceneTempID() == startScene, errQuestZone);
	}
	if (nAcceptType == qatNpc)
	{
		if (pQuestData->nStartNpcID != INVALID_OBJECT_ID)
		{
			const int alt=m_pOwner->GetScene()?AlternateOffer(pQuestData->nQuestID,pQuestData->nStartNpcID,m_pOwner->GetScene()->GetSceneTempID()):0;
            PROCESS_ERROR_RET_CODE(CheckNpc(pQuestData->nStartNpcID,nAcceptType) ||
                (alt>0 && CheckNpc(alt,nAcceptType)),errQuestNpcTooFar);
		}
	}
	else if (nAcceptType == qatShare)
	{
		CRole* poSharer = CGameWorld::GetInstance().FindValidRole(nSrcID);
		PROCESS_ERROR_RET_CODE(poSharer, errQuestNoSharer);

		LOG_PROCESS_ERROR(pQuestData->bCanShare);
		PROCESS_ERROR_RET_CODE(poSharer->GetSceneID() == m_pOwner->GetSceneID(), errQuestShareNotSameScene);
		PROCESS_ERROR_RET_CODE(((m_pOwner->GetTeamID() != 0) && (m_pOwner->GetTeamID() == poSharer->GetTeamID())), errQuestNoShareTeam);
	}
	else if (nAcceptType == qatEmegency)
	{
		UINT32 dwCompleteDay = (m_dwLastCompleteEmergencyQuestTime + CGameWorld::GetInstance().GetTimeZone()) / 86400;
		UINT32 dwCurrentDay = (CGameWorld::GetInstance().GetGameTime() + CGameWorld::GetInstance().GetTimeZone()) / 86400;
		if (dwCompleteDay != dwCurrentDay)
		{
			m_nCompleteEmergencyQuestCount = 0;
			m_dwLastCompleteEmergencyQuestTime = CGameWorld::GetInstance().GetGameTime();
		}
		PROCESS_ERROR_RET_CODE(m_nCompleteEmergencyQuestCount < MAX_EMERGENCY_QUEST_COMPLETE_PER_DAY, errQuestMaxCompleted);
	}
	else if (nAcceptType == qatPublish)
	{
		// Do Nothing
	}
    else if (nAcceptType == qatItem)
    {
        // Do Nothing
    }
	else
	{
		LOG_PROCESS_ERROR(FALSE);
	}

	if (pQuestData->nStartItemID != INVALID_OBJECT_ID)
	{
		LOG_PROCESS_ERROR(m_pOwner->GetItemBag()->GetItemCount(pQuestData->nStartItemID) > 0);
	}

	if (pQuestData->nYearLimit != 0)
	{
		PROCESS_ERROR_RET_CODE(pQuestData->nYearLimit == rcLocalTime.tm_year + 1900, errQuestTime);
	}

	if (pQuestData->nMonthLimit != -1)
	{
		PROCESS_ERROR_RET_CODE(pQuestData->nMonthLimit == rcLocalTime.tm_mon + 1, errQuestTime);
	}

	if (pQuestData->nStartWeekday != -1)
	{
		INT32 nStartWday = pQuestData->nStartWeekday;
		INT32 nEndWday = (pQuestData->nStartWeekday + pQuestData->nWeekdayDuration) % 7;
		if (nStartWday <= nEndWday)
		{
			PROCESS_ERROR_RET_CODE(rcLocalTime.tm_wday >= nStartWday && rcLocalTime.tm_wday <= nEndWday, errQuestTime);
		}
		else
		{
			PROCESS_ERROR_RET_CODE(rcLocalTime.tm_wday >= nStartWday || rcLocalTime.tm_wday <= nEndWday, errQuestTime);
		}
	}
	else if (pQuestData->nStartMonthday != 0)
	{
		INT32 nStartMday = pQuestData->nStartMonthday;
		INT32 nEndMday = pQuestData->nStartMonthday + pQuestData->nMonthdayDuration;
		PROCESS_ERROR_RET_CODE(rcLocalTime.tm_mday >= nStartMday && rcLocalTime.tm_mday <= nEndMday, errQuestTime);
	}
	else if (pQuestData->dwAcceptStartTime != -1)
	{
		INT32 nDayTime = CGameWorld::GetInstance().GetGameTime() % 86400;
		PROCESS_ERROR_RET_CODE(CGameWorld::GetInstance().GetGameTime() >= pQuestData->dwAcceptStartTime, errQuestTime);
		PROCESS_ERROR_RET_CODE(CGameWorld::GetInstance().GetGameTime() <= pQuestData->dwAcceptEndTime, errQuestTime);
		PROCESS_ERROR_RET_CODE(nDayTime >= pQuestData->nAcceptStartDayTime, errQuestTime);
		PROCESS_ERROR_RET_CODE(nDayTime <= pQuestData->nAcceptEndDayTime, errQuestTime);
	}

	if (pQuestData->nMinLevelLimit != 0)
	{
		PROCESS_ERROR_RET_CODE(m_pOwner->GetLevel() >= pQuestData->nMinLevelLimit, errQuestLevel);
	}

	if (pQuestData->nMaxLevelLimit != 0)
	{
		PROCESS_ERROR_RET_CODE(m_pOwner->GetLevel() <= pQuestData->nMaxLevelLimit, errQuestLevel);
	}

	if (pQuestData->nBuffIDLimit != INVALID_OBJECT_ID)
	{
		CAuraInstance* pAuraInstance = m_pOwner->GetFirstAura(pQuestData->nBuffIDLimit);
		PROCESS_ERROR_RET_CODE(pAuraInstance, errQuestBuffNotFound);
		//PROCESS_ERROR_RET_CODE(pAuraInstance->GetLevel() == pQuestData->nBuffLevelLimit, errQuestBuffNotFound);
	}

	if (pQuestData->nMoneyTypeLimit != MONEYTYPE_INVALID)
	{
		INT32 nMoneyAmount = m_pOwner->GetItemBag()->GetMoney(pQuestData->nMoneyTypeLimit);
		PROCESS_ERROR_RET_CODE(nMoneyAmount >= pQuestData->nMoneyAmountLimit, errQuestNotEnoughMoney);
	}

	if (pQuestData->nReputationForceID != INVALID_FORCE_ID)
	{
		INT32 nReputation = m_pOwner->GetReputation().GetValue(pQuestData->nReputationForceID);
		if (pQuestData->nReputationMinLimit)
		{
			PROCESS_ERROR_RET_CODE(nReputation >= pQuestData->nReputationMinLimit, errQuestLowReputation);
		}
		if (pQuestData->nReputationMaxLimit)
		{
			PROCESS_ERROR_RET_CODE(nReputation <= pQuestData->nReputationMaxLimit, errQuestHighReputation);
		}
	}

	for (INT32 nItemIndex = 0; nItemIndex < MAX_CONDITION_PER_QUEST; nItemIndex++)
	{
		if (pQuestData->vecItemLimitID[nItemIndex] != 0)
		{
			INT32 nItemCount = m_pOwner->GetItemBag()->GetItemCount(pQuestData->vecItemLimitID[nItemIndex]);
			PROCESS_ERROR_RET_CODE(nItemCount >= pQuestData->vecItemLimitCnt[nItemIndex], errQuestNotEnoughItem);
		}
	}

	if (pQuestData->nLimitVarID1 != INVALID_VARIABLE_ID)
	{
		PROCESS_ERROR_RET_CODE(_CheckVariable(NULL, pQuestData->nLimitVarID1, pQuestData->nLimitVarValue1), errQuestLimitVar);
	}

	if (pQuestData->nLimitVarID2 != INVALID_VARIABLE_ID)
	{
		PROCESS_ERROR_RET_CODE(_CheckVariable(NULL, pQuestData->nLimitVarID2, pQuestData->nLimitVarValue2), errQuestLimitVar);
	}

	if (pQuestData->nOfferMoneyType != MONEYTYPE_INVALID)
	{
		INT32 nMoneyAmount = m_pOwner->GetItemBag()->GetMoney(pQuestData->nOfferMoneyType);
		if (pQuestData->nOfferMoneyAmount > 0)
		{
			PROCESS_ERROR_RET_CODE(nMoneyAmount + pQuestData->nOfferMoneyAmount <= MAX_MONEY, errQuestTooMuchMoney);
		}
		else if (pQuestData->nOfferMoneyAmount < 0)
		{
			PROCESS_ERROR_RET_CODE(nMoneyAmount + pQuestData->nOfferMoneyAmount >= 0, errQuestNotEnoughMoney);
		}
	}

	if (pQuestData->nOfferItemID != INVALID_OBJECT_ID)
	{
		const ITEM_DATA* pItem = GetItemData(pQuestData->nOfferItemID);
		LOG_PROCESS_ERROR(pItem);		
		LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetItemBag()->GetFreeSlots(CONSLOT_DEFAULT) > 1, errQuestItemBagFull);
	}

	// Call script
	if ( '\0' != pQuestData->szBeforeAcceptScriptName[0])
	{
		INT32 nRetCode = 0;
		CLuaScript* poScript = CScriptMgr::GetInstance().FindScript(QUEST_SCRIPT_NAME);
		LOG_PROCESS_ERROR_RET_CODE(poScript, errQuestCannotFindScript);

		nRetCode = poScript->CallFunction(pQuestData->szBeforeAcceptScriptName, "o:d", m_pOwner, "CRole", &nResult);
		LOG_PROCESS_ERROR(nRetCode);
		LOG_PROCESS_ERROR(nResult == errSuccess);
	}

	nResult = errSuccess;
Exit0:
	return nResult;
}

#ifndef _ROBOT
bool cqyh::starter_weapon::Worn(CRole* role)
{
    if (!role || !role->GetItemBag()) return false;
    const auto* weapon = role->GetItemBag()->GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND);
    return weapon && Matches(role->GetClass(), weapon->m_iteminfo.m_nTemplateID);
}

void cqyh::starter_weapon::Refresh(CRole* role, bool notify)
{
    if (!role || !role->GetQuestList().GetAcceptedQuest(Quest)) return;
    const int old = role->GetClientVariable(Index);
    const int current = Progress(old, Worn(role));
    if (current == old || !role->SetClientVariable(Index, current)) return;
    if (notify && !role->IsLoading())
        CCliMessageHandler::GetInstance().DoSyncClientVariables(role);
}
#endif

INT32 CQuestList::Accept(INT32 nQuestID)
{
	INT32 nResult = errUnknownError;
	INT32 nRetCode = 0;
	const QUEST_DATA * pQuestData = NULL;
	ACCEPTED_QUEST AcceptedQuest;

	LOG_PROCESS_ERROR(m_pOwner);

	pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(nQuestID);
	LOG_PROCESS_ERROR(pQuestData);

	memset(&AcceptedQuest, 0, sizeof(AcceptedQuest));
	AcceptedQuest.nQuestID = nQuestID;
	AcceptedQuest.dwAcceptTime = CGameWorld::GetInstance().GetGameTime();

	if (!_IsEmergencyQuest(nQuestID))
	{
		m_AcceptedNormalQuestList.push_back(AcceptedQuest);
	}
	else
	{
		if (m_AcceptedEmergencyQuestList.size() >= MAX_ACCEPTED_EMERGENCY_QUEST_COUNT)
		{
            nRetCode = CanAbandon(nQuestID);
            LOG_PROCESS_ERROR(nRetCode);
			nRetCode = Abandon(nQuestID);
			LOG_PROCESS_ERROR(nRetCode);
		}

		m_AcceptedEmergencyQuestList.push_back(AcceptedQuest);
	}

#ifndef _ROBOT

	if (nQuestID >= REWARD_QUEST_START_ID && nQuestID < REWARD_QUEST_START_ID + MAX_REWARD_QUEST_COUNT)
	{
		INT32 nIndex = CDailyQuestMgr::GetInstance().GetIndexByQuestID(m_nRewardIndex, pQuestData->nQuestID);
		LOG_PROCESS_ERROR(nIndex != -1);

		m_qwRewardAccepted |= (UINT64)1<<nIndex;
	}

	// offer
	if (pQuestData->nOfferMoneyType != MONEYTYPE_INVALID && pQuestData->nOfferMoneyAmount != 0)
	{
		if (pQuestData->nOfferMoneyAmount > 0)
		{
			m_pOwner->GetItemBag()->AddMoney(pQuestData->nOfferMoneyType, pQuestData->nOfferMoneyAmount, MONEYLOG_QUEST_PREPAY, 0);
			CStatistic::GetInstance().OnAddMoney(m_pOwner, avdQuestMoneyTotal, pQuestData->nOfferMoneyType, pQuestData->nOfferMoneyAmount);
		}
		else
		{
			m_pOwner->GetItemBag()->SubMoney(pQuestData->nOfferMoneyType, -pQuestData->nOfferMoneyAmount, MONEYLOG_QUEST_COST, 0);
		}
	}

	if (pQuestData->nOfferBuffID != INVALID_OBJECT_ID)
	{
		CAura* pAura;
		CAuraInstance* pAuraInstance;

		pAura = CSpellConfig::GetInstance().FindAuraTemplate(pQuestData->nOfferBuffID);
		LOG_PROCESS_ERROR(pAura);

		pAuraInstance = m_pOwner->AppendAura(pAura, m_pOwner, m_pOwner->GetObjID(), NULL, 0, 0, 0, 0);
		LOG_PROCESS_ERROR(pAuraInstance);
	}

	if (pQuestData->nOfferItemID != INVALID_OBJECT_ID)
	{
		nRetCode = m_pOwner->GetItemBag()->AddItem(pQuestData->nOfferItemID, pQuestData->nOfferItemCnt, ITEMLOG_QUEST_PREPAY, 0, FALSE);
		LOG_PROCESS_ERROR(nRetCode == errSuccess);
	}

	for (INT32 nIndex = 0; nIndex < CHECK_KILL_PLAYER_CONDITION; nIndex++)
	{
		if (pQuestData->nCheckKillPlayerCount[nIndex] != 0)
		{
			m_bRecodeKillPlayer = TRUE;
		}
	}

	for (INT32 nCheckVarIndex = 0; nCheckVarIndex < MAX_CHECK_VAR_COUNT; nCheckVarIndex++)
	{

		if (pQuestData->nCheckVarID[nCheckVarIndex] != INVALID_VARIABLE_ID)
		{
			nRetCode = _SetItemRecycleVariable(pQuestData->nCheckVarID[nCheckVarIndex]);
			LOG_PROCESS_ERROR(nRetCode);
		}
	}

	// Call script
	if ( '\0' != pQuestData->szAfterAcceptScriptName[0])
	{
		INT32 nRetCode = 0;
		CLuaScript* poScript = CScriptMgr::GetInstance().FindScript(QUEST_SCRIPT_NAME);
		LOG_PROCESS_ERROR_RET_CODE(poScript, errQuestCannotFindScript);

		nRetCode = poScript->CallFunction(pQuestData->szAfterAcceptScriptName, "o", m_pOwner, "CRole");
		LOG_PROCESS_ERROR(nRetCode);
	}

	if (!m_pOwner->IsLoading())
	{
		nRetCode = CCliMessageHandler::GetInstance().DoAcceptQuest(m_pOwner, nQuestID);
        if(cqyh::story::Contains(nQuestID) && m_pOwner->GetLevel()>=32) {
            const BOOL sent=CCliMessageHandler::GetInstance().DoSyncQuestList(m_pOwner);
            INF("WS story accepted role=%u quest=%d delta=%d sync=%d",m_pOwner->GetObjID(),nQuestID,nRetCode,sent);
        }
        if (nQuestID == cqyh::starter_weapon::Quest)
            cqyh::starter_weapon::Refresh(m_pOwner, true);
		LOG_PROCESS_ERROR(nRetCode);
	}
	
	nRetCode = CCliMessageHandler::GetInstance().DoDLAcceptQuest(m_pOwner, nQuestID);
	LOG_CHECK_ERROR(nRetCode);

#endif

	nResult = errSuccess;
Exit0:
	return nResult;
}

INT32 CQuestList::CanComplete(INT32 nQuestID)
{
    return CheckCompletion(nQuestID, false);
}

INT32 CQuestList::CanNavigateToFinish(INT32 nQuestID)
{
    // Read-only objective check: no NPC-distance, reward-capacity or Lua
    // completion callback. A teleport must never submit/reward the quest.
    return CheckCompletion(nQuestID, true);
}

INT32 CQuestList::CheckCompletion(INT32 nQuestID, bool navigationOnly)
{
	INT32 nRetCode = 0;
	INT32 nResult = errUnknownError;
	UINT32 dwRewardDefaultItemCount = 0;

	const QUEST_REWARD_DATA* pReward = NULL;
	const QUEST_DATA* pQuestData = NULL; 
	const ACCEPTED_QUEST* pAcceptedQuest = NULL;

	LOG_PROCESS_ERROR(m_pOwner);

	pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(nQuestID);
	LOG_PROCESS_ERROR(pQuestData);

    if(!navigationOnly&&nQuestID==WsEmergencyGuideQuest)m_pOwner->TryDailyRefresh();

	pAcceptedQuest = GetAcceptedQuest(nQuestID);
	LOG_PROCESS_ERROR_RET_CODE(pAcceptedQuest, errQuestAlreadyCompleted);

	pReward = _GetQuestReward(pQuestData);
	LOG_PROCESS_ERROR(pReward);

	if (pQuestData->nQuestID >= 0 && pQuestData->nQuestID < MAX_NORMAL_QUEST_COUNT)
	{
		LOG_PROCESS_ERROR((m_byNormalQuest[pQuestData->nQuestID/8] & ((UINT8)1<<(pQuestData->nQuestID%8))) == 0);
	}
	else if (cqyh::quests::FindExtendedMilestone(pQuestData->nQuestID))
	{
		PROCESS_ERROR_RET_CODE(!IsQuestCompleted(pQuestData->nQuestID), errQuestAlreadyCompleted);
	}
	else if (pQuestData->nQuestID >= REPEAT_QUEST_START_ID && pQuestData->nQuestID < REPEAT_QUEST_START_ID + MAX_REPEAT_QUEST_COUNT)
	{
		LOG_PROCESS_ERROR(pQuestData->nQuestID < REPEAT_QUEST_START_ID + MAX_REPEAT_QUEST_COUNT);

		INT32 nCompletedCount = m_byRepeatQuest[pQuestData->nQuestID - REPEAT_QUEST_START_ID];
		PROCESS_ERROR_RET_CODE(nCompletedCount < pQuestData->nMaxCompletedCount, errQuestMaxCompleted);
	}
	else if (pQuestData->nQuestID >= CIRCLE_QUEST_START_ID && pQuestData->nQuestID < CIRCLE_QUEST_START_ID + MAX_CIRCLE_QUEST_COUNT)
	{
		LOG_PROCESS_ERROR((pQuestData->nCircleID > 0) &&(pQuestData->nCircleID <= MAX_CIRCLE_QUEST_COUNT));
		const CIRCLE_QUEST_DATA *pCircleQuestData =  CDataManager<CIRCLE_QUEST_DATA>::GetInstance().GetData(MAKE_CIRCLE_QUEST_KEY(pQuestData->nCircleID, 
			(m_stCircleQuest[pQuestData->nCircleID-1].nCompleteCount+1), m_pOwner->GetLevel()));

		LOG_PROCESS_ERROR(pCircleQuestData);
		LOG_PROCESS_ERROR(pQuestData->nQuestID == m_stCircleQuest[pQuestData->nCircleID-1].nQuestID);
		LOG_PROCESS_ERROR(m_stCircleQuest[pQuestData->nCircleID-1].nCompleteCount < pCircleQuestData->nMaxCirclePerDay);
		LOG_PROCESS_ERROR(m_stCircleQuest[pQuestData->nCircleID-1].nCircleNumber < pCircleQuestData->nMaxQuestPerNum);
	}
	else if (pQuestData->nQuestID >= REWARD_QUEST_START_ID && pQuestData->nQuestID < REWARD_QUEST_START_ID + MAX_REWARD_QUEST_COUNT)
	{
		LOG_PROCESS_ERROR_RET_CODE((m_dwRewardBoughtTime + m_nRewardQuestRemainCompleteTime) > 0, errQuestDailyCompleteTimeOut);		
	}
	else if (pQuestData->nQuestID >= EMERGENCY_QUEST_START_ID && pQuestData->nQuestID < EMERGENCY_QUEST_START_ID + MAX_EMERGENCY_QUEST_COUNT)
	{

	}
	else
	{
		LOG_PROCESS_ERROR(FALSE);
	}

	if (pQuestData->nQuestType != qtInvalid)
	{
		LOG_PROCESS_ERROR_RET_CODE(_CheckType(pQuestData->nQuestType), errQuestDailyCompleteFull);

		if (pQuestData->nQuestType == qtMaster)
		{
			CTeamInGS* pTeam = NULL;
			INT64 llShareDistance2 = g_GWConfig.nExpShareDistance * POINT_PER_CM * g_GWConfig.nExpShareDistance * POINT_PER_CM;
			BOOL bWithMaster = FALSE;

			PROCESS_ERROR(m_pOwner->GetTeamID() != INVALID_OBJECT_ID);

			pTeam = CGameWorld::GetInstance().FindTeam(m_pOwner->GetTeamID());
			LOG_PROCESS_ERROR(pTeam);

			for (INT32 nMemberIndex = 0; nMemberIndex < pTeam->GetMaxMemberCount(); nMemberIndex++)
			{
				CRole* poTeamMember = CGameWorld::GetInstance().FindValidRole(pTeam->GetMemberTable(nMemberIndex).dwRoleID);

				if (poTeamMember && poTeamMember->GetScene() == m_pOwner->GetScene() && m_pOwner->GetObjID() != poTeamMember->GetObjID())
				{
					if (m_pOwner->GetDistance3D(poTeamMember) <= llShareDistance2)
					{
						if (m_pOwner->IsMasterRelationship(poTeamMember))
						{
							bWithMaster = TRUE;
							break;
						}
					}
				}
			}
			PROCESS_ERROR(bWithMaster);
		}
	}

	if (pQuestData->nDurationLimit != 0)
	{
		LOG_PROCESS_ERROR_RET_CODE((CGameWorld::GetInstance().GetGameTime() - pAcceptedQuest->dwAcceptTime) <= pQuestData->nDurationLimit, errQuestTimeLimit); 
	}

	if (pQuestData->nCheckLevel != 0)
	{
		LOG_PROCESS_ERROR_RET_CODE(m_pOwner->GetLevel() >= pQuestData->nCheckLevel, errQuestCheckLevel); 
	}

	if (pQuestData->nTalkNpcID != INVALID_OBJECT_ID)
	{
		PROCESS_ERROR_RET_CODE(pQuestData->nTalkVarID >= 0 && pQuestData->nTalkVarID < MAX_VARIABLE_PER_QUEST, errQuestVarIndex);
		PROCESS_ERROR_RET_CODE(pAcceptedQuest->nVariable[pQuestData->nTalkVarID] == 1, errQuestTalkNotCompleted);
	}

	PROCESS_ERROR_RET_CODE(cqyh::quest_locations::CanCompleteHere(m_pOwner,nQuestID), errQuestExplore);

	if (pQuestData->nExploreVarID != -1)
	{
		PROCESS_ERROR_RET_CODE(pQuestData->nExploreVarID >= 0 && pQuestData->nExploreVarID < MAX_VARIABLE_PER_QUEST, errQuestVarIndex);
		PROCESS_ERROR_RET_CODE(pAcceptedQuest->nVariable[pQuestData->nExploreVarID] == 1, errQuestExplore);
	}

	// Any value that is not a player class (the data uses QUEST_ANY_CLASS = 8, as in the 1.05 tables) means no class restriction.
	if (pQuestData->nClassLimit >= clsPlayerBegin && pQuestData->nClassLimit < clsPlayerEnd)
	{
		PROCESS_ERROR_RET_CODE(m_pOwner->GetClass() == pQuestData->nClassLimit, errQuestClass);
	}

	if (pQuestData->nSexLimit != cstInvalid)
	{
		PROCESS_ERROR_RET_CODE(m_pOwner->GetSex() == pQuestData->nSexLimit, errQuestSex);
	}

	if (!navigationOnly && pQuestData->nFinishNpc != INVALID_OBJECT_ID)
	{
		// CheckNpc verifies the template, current scene instance and distance.
		PROCESS_ERROR_RET_CODE(CheckNpc(pQuestData->nFinishNpc, qatNpc), errQuestNpcTooFar);
	}

	if (pQuestData->nCheckBuffID != INVALID_OBJECT_ID)
	{
		CAuraInstance* pAuraInstance = m_pOwner->GetFirstAura(pQuestData->nCheckBuffID);
		PROCESS_ERROR_RET_CODE(pAuraInstance, errQuestBuffNotFound);
	}

	if (pQuestData->nFinishItemID != INVALID_OBJECT_ID)
	{
		LOG_PROCESS_ERROR(m_pOwner->GetItemBag()->GetItemCount(pQuestData->nFinishItemID) > 0);
	}

	for (INT32 nNpcIndex = 0; nNpcIndex < MAX_CONDITION_PER_QUEST; nNpcIndex++)
	{
		if (pQuestData->nCheckKillNpcID[nNpcIndex] != INVALID_OBJECT_ID ||
			pQuestData->nCheckKillNpcGroupID[nNpcIndex] != 0)
		{
			INT32 nKillNpcCount = pAcceptedQuest->nKillNpcCount[nNpcIndex];
			PROCESS_ERROR_RET_CODE(nKillNpcCount >= pQuestData->nCheckKillNpcCnt[nNpcIndex], errQuestNotEnoughKill);
		}
	}

	for (INT32 nDoodadIndex = 0; nDoodadIndex < MAX_CONDITION_PER_QUEST; nDoodadIndex++)
	{
		if (pQuestData->nCheckKillDoodadID[nDoodadIndex] != INVALID_OBJECT_ID)
		{
			INT32 nDoodadCount = pAcceptedQuest->nKillDoodadCount[nDoodadIndex];
			PROCESS_ERROR_RET_CODE(nDoodadCount >= pQuestData->nCheckKillDoodadCnt[nDoodadIndex], errQuestDoodad);
		}
	}

	for (INT32 nItemIndex = 0; nItemIndex < MAX_CONDITION_PER_QUEST; nItemIndex++)
	{
		if (pQuestData->nCheckKillItemNpcID[nItemIndex] != INVALID_OBJECT_ID)
		{
			PROCESS_ERROR_RET_CODE(pAcceptedQuest->nCheckItemCount[nItemIndex] >= pQuestData->nCheckKillItemCnt[nItemIndex], errQuestNotEnoughItem);
		}

		if (pQuestData->nCheckItemID[nItemIndex] != INVALID_OBJECT_ID)
		{
			PROCESS_ERROR_RET_CODE(m_pOwner->GetItemBag()->GetItemCount(pQuestData->nCheckItemID[nItemIndex]) >= pQuestData->nCheckItemCount[nItemIndex], errQuestNotEnoughItem);
		}
	}

	if (pQuestData->nCheckReputationForceID != INVALID_FORCE_ID)
	{
		INT32 nReputation = m_pOwner->GetReputation().GetValue(pQuestData->nCheckReputationForceID);

		PROCESS_ERROR_RET_CODE(nReputation >= pQuestData->nCheckReputationForceValue, errQuestLowReputation);
	}

	for (INT32 nCheckVarIndex = 0; nCheckVarIndex < MAX_CHECK_VAR_COUNT; nCheckVarIndex++)
	{
		if (pQuestData->nCheckVarID[nCheckVarIndex] != INVALID_VARIABLE_ID)
		{
			PROCESS_ERROR_RET_CODE(_CheckVariable(pAcceptedQuest, pQuestData->nCheckVarID[nCheckVarIndex], pQuestData->nCheckVarValue[nCheckVarIndex]), errQuestLimitVar);
		}
	}

    if (navigationOnly) {
        for (int i=0;i<CHECK_KILL_PLAYER_CONDITION;++i) {
            if (pAcceptedQuest->nKillPlayerCount[i]<pQuestData->nCheckKillPlayerCount[i]) return errQuestKillPlayer;
            if (pQuestData->nCheckKillBufPlayerBufID[i]!=0 && pAcceptedQuest->nKillBufPlayerCount[i]<pQuestData->nCheckKillBufPlayerCount[i]) return errQuestKillBufPlayer;
        }
        return errSuccess;
    }

	if (pReward->nAwardMoneyType1 != MONEYTYPE_INVALID && pReward->nAwardMoneyAmount1 != 0)
	{
		const INT64 nMoneyAmount = m_pOwner->GetItemBag()->GetMoney(pReward->nAwardMoneyType1);
		const INT64 nSameCurrencyReward = pReward->nAwardMoneyType1 == pReward->nAwardMoneyType2 ? pReward->nAwardMoneyAmount2 : 0;
		PROCESS_ERROR_RET_CODE(nMoneyAmount + pReward->nAwardMoneyAmount1 + nSameCurrencyReward <= MAX_MONEY, errQuestTooMuchMoney);
	}

	if (pReward->nAwardMoneyType2 != MONEYTYPE_INVALID && pReward->nAwardMoneyAmount2 != 0)
	{
		const INT64 nMoneyAmount = m_pOwner->GetItemBag()->GetMoney(pReward->nAwardMoneyType2);
		PROCESS_ERROR_RET_CODE(nMoneyAmount + pReward->nAwardMoneyAmount2 <= MAX_MONEY, errQuestTooMuchMoney);
	}

	for (INT32 nItemIndex = 0; nItemIndex < MAX_REWARD_PER_QUEST; nItemIndex++)
	{
		if (pReward->vecAwardItemID[nItemIndex] != INVALID_OBJECT_ID)
		{
			const ITEM_DATA* pItem = GetItemData(pReward->vecAwardItemID[nItemIndex]);
			LOG_PROCESS_ERROR(pItem);

			dwRewardDefaultItemCount++;
		}
	}

	for(INT32 nIndex = 0; nIndex < CHECK_KILL_PLAYER_CONDITION; nIndex++)
	{
		if (pQuestData->nCheckKillPlayerCount[nIndex] != 0)
		{
			LOG_PROCESS_ERROR_RET_CODE(pAcceptedQuest->nKillPlayerCount[nIndex] >= pQuestData->nCheckKillPlayerCount[nIndex], errQuestKillPlayer);
		}

		if (pQuestData->nCheckKillBufPlayerBufID[nIndex] != 0)
		{
			PROCESS_ERROR_RET_CODE(pAcceptedQuest->nKillBufPlayerCount[nIndex] >= pQuestData->nCheckKillBufPlayerCount[nIndex], errQuestKillBufPlayer);
		}
	}

	PROCESS_ERROR_RET_CODE(dwRewardDefaultItemCount <= m_pOwner->GetItemBag()->GetFreeSlots(CONSLOT_DEFAULT), errQuestItemBagFull);

	// Call script
	if ( '\0' != pQuestData->szBeforeCompleteScriptName[0])
	{
		INT32 nRetCode = 0;
		CLuaScript* poScript = CScriptMgr::GetInstance().FindScript(QUEST_SCRIPT_NAME);
		LOG_PROCESS_ERROR_RET_CODE(poScript, errQuestCannotFindScript);

		nRetCode = poScript->CallFunction(pQuestData->szBeforeCompleteScriptName, "o:d", m_pOwner, "CRole", &nResult);
		LOG_PROCESS_ERROR(nRetCode);
		LOG_PROCESS_ERROR(nResult == errSuccess);
	}

	nResult = errSuccess;
Exit0:
	return nResult;
}

#ifndef _ROBOT
namespace {
// Shipping ESQT_Auto. The four mine stages and their three predecessors
// are kill-only, with no choice of reward. Never submit the NPC turn-in 1899.
void FinishReadyJuniorHunt(CQuestList& quests, CRole* role)
{
    for(int id=1901; id<=1907; ++id) {
        if(!quests.GetAcceptedQuest(id) || quests.IsQuestCompleted(id)) continue;
        const auto* data=CDataManager<QUEST_DATA>::GetInstance().GetData(id);
        if(!data || data->nFinishNpc!=INVALID_OBJECT_ID || data->stRewardData.bNeedSelectAward)continue;
        if(quests.CanComplete(id)!=errSuccess)continue;
        if(quests.Complete(id)!=errSuccess)continue;
        auto& msg=CCliMessageHandler::GetInstance();
        LOG_CHECK_ERROR(msg.DoDLCompleteQuest(role,id));
        LOG_CHECK_ERROR(msg.DoSaveRole(role,FALSE));
    }
}
}
#endif
#include "ws_story.inc"
INT32 CQuestList::Complete(INT32 nQuestID, INT32 nSelectedAwardIdx)
{
	INT32 nResult = errUnknownError;
	INT32 nRetCode = 0;
	#ifndef _ROBOT
    const int oldStoryLevel=m_pOwner?m_pOwner->GetLevel():0;
    StoryScope completing(this);
#endif
    INT32 nSelectAwardItemTemplateID = 0;
	INT32 nSelectAwardItemCount = 0;
	const QUEST_DATA* pQuestData = NULL;
	const QUEST_REWARD_DATA* pRewardData = NULL;
	ACCEPTED_QUEST_LIST::iterator it;
	CItemBag* pItemBag = m_pOwner->GetItemBag();

	LOG_PROCESS_ERROR(m_pOwner);

	pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(nQuestID);
	LOG_PROCESS_ERROR(pQuestData);

    // Bring the normal role daily state forward before a real completion;
    // a quest left accepted across midnight cannot retain yesterday's count.
    if(nQuestID==WsEmergencyGuideQuest||WsEmergencyGuideSource(nQuestID))m_pOwner->TryDailyRefresh();

	pRewardData = _GetQuestReward(pQuestData);
	LOG_PROCESS_ERROR(pRewardData);

	LOG_PROCESS_ERROR(pRewardData);

	if (pRewardData->bNeedSelectAward)
	{
		INT32 nSelectIndex = 0;
		// A client without a usable class reward can submit the documented -1
		// sentinel. Reject the missing/invalid choice as a business error before
		// mutating quest state; never select a reward on the player's behalf.
		LOG_PROCESS_ERROR_RET_CODE(nSelectedAwardIdx >= 0 && nSelectedAwardIdx < MAX_SELECTABLE_REWARD_COUNT, errQuestSelectItemClass);
		LOG_PROCESS_ERROR_RET_CODE(pRewardData->vecSelectableAwardItemID[nSelectedAwardIdx] != INVALID_OBJECT_ID, errQuestSelectItemClass);

		const ITEM_DATA* pNeedSelectItemData = GetItemData(pRewardData->vecSelectableAwardItemID[nSelectedAwardIdx]);
		LOG_PROCESS_ERROR_RET_CODE(pNeedSelectItemData, errQuestSelectItemClass);

		// Validate class before changing quest state or consuming items.
		LOG_PROCESS_ERROR_RET_CODE(pNeedSelectItemData->m_byRequireClass & (1 << m_pOwner->GetClass()), errQuestSelectItemClass);

		if (pNeedSelectItemData->m_byRequireClass & (1 << m_pOwner->GetClass()))
		{
			nSelectAwardItemTemplateID = pNeedSelectItemData->m_nTemplateID;
			LOG_PROCESS_ERROR_RET_CODE(nSelectAwardItemTemplateID != 0, errQuestSelectItemClass);

			nSelectAwardItemCount = pRewardData->vecSelectableAwardItemCnt[nSelectedAwardIdx];

			UINT32 nRewardSlots = nSelectAwardItemCount;
			for (INT32 i = 0; i < MAX_REWARD_PER_QUEST; ++i)
				if (pRewardData->vecAwardItemID[i] != INVALID_OBJECT_ID)
					++nRewardSlots;
			LOG_PROCESS_ERROR_RET_CODE(nRewardSlots <= m_pOwner->GetItemBag()->GetFreeSlots(CONSLOT_DEFAULT), errQuestItemBagFull);
		}


//		for (INT32 nIndex = 0; nIndex < MAX_SELECTABLE_REWARD_COUNT; nIndex++)
//		{
//			const ITEM_DATA* pNeedSelectItemData = GetItemData(pRewardData->vecSelectableAwardItemID[nIndex]);
//			LOG_PROCESS_ERROR(pNeedSelectItemData);			
//
//			if (pNeedSelectItemData->m_byRequireClass & (1 << m_pOwner->GetClass()))
//			{
//				nSelectIndex++;
//			}
//
//			if (nSelectIndex == (nSelectedAwardIdx+1))
//			{
//				nSelectAwardItemTemplateID = pNeedSelectItemData->m_nTemplateID;
//				nSelectAwardItemCount = pRewardData->vecSelectableAwardItemCnt[nIndex];
//
//				LOG_PROCESS_ERROR_RET_CODE(nSelectAwardItemCount <= m_pOwner->GetItemBag()->GetFreeSlots(CONSLOT_DEFAULT), errQuestItemBagFull);
//				break;
//			}
//		}
//
//		LOG_PROCESS_ERROR_RET_CODE(nSelectAwardItemTemplateID != 0, errQuestSelectItemClass);
	}

	it = _GetAcceptedQuest(nQuestID);
	if (_IsEmergencyQuest(nQuestID))
	{
		LOG_PROCESS_ERROR(!m_AcceptedEmergencyQuestList.empty());
		LOG_PROCESS_ERROR(it != m_AcceptedEmergencyQuestList.end());
	}
	else
	{
		LOG_PROCESS_ERROR(!m_AcceptedNormalQuestList.empty());
		LOG_PROCESS_ERROR(it != m_AcceptedNormalQuestList.end());
	}

	// Call script
	if ( '\0' != pQuestData->szAfterCompleteScriptName[0])
	{
		CLuaScript* poScript = CScriptMgr::GetInstance().FindScript(QUEST_SCRIPT_NAME);
		LOG_PROCESS_ERROR_RET_CODE(poScript, errQuestCannotFindScript);

		nRetCode = poScript->CallFunction(pQuestData->szAfterCompleteScriptName, "o", m_pOwner, "CRole");
		LOG_PROCESS_ERROR(nRetCode);
	}

	if (_IsEmergencyQuest(nQuestID))
	{
		m_AcceptedEmergencyQuestList.erase(it);
	}
	else
	{
		m_AcceptedNormalQuestList.erase(it);
	}

	if (pQuestData->nQuestID >= 0 && pQuestData->nQuestID < MAX_NORMAL_QUEST_COUNT)
	{
		m_byNormalQuest[pQuestData->nQuestID/8] |= (1 << (pQuestData->nQuestID%8));
	}
	else if (const auto* milestone=cqyh::quests::FindExtendedMilestone(pQuestData->nQuestID))
	{
		m_pOwner->SetVariable(milestone->persisted, 1);
	}
	else if (pQuestData->nQuestID >= EMERGENCY_QUEST_START_ID && pQuestData->nQuestID < EMERGENCY_QUEST_START_ID + MAX_EMERGENCY_QUEST_COUNT)
	{

	}
	else if (pQuestData->nQuestID >= REPEAT_QUEST_START_ID && pQuestData->nQuestID < REPEAT_QUEST_START_ID + MAX_REPEAT_QUEST_COUNT)
	{
		m_byRepeatQuest[pQuestData->nQuestID - REPEAT_QUEST_START_ID]++;
	}
	else if (pQuestData->nQuestID >= CIRCLE_QUEST_START_ID && pQuestData->nQuestID < CIRCLE_QUEST_START_ID + MAX_CIRCLE_QUEST_COUNT)
	{
		const CIRCLE_QUEST_DATA *pCircleQuestData =  CDataManager<CIRCLE_QUEST_DATA>::GetInstance().GetData(MAKE_CIRCLE_QUEST_KEY(pQuestData->nCircleID, 
			(m_stCircleQuest[pQuestData->nCircleID-1].nCompleteCount+1), m_pOwner->GetLevel()));

		LOG_PROCESS_ERROR(pCircleQuestData);

		if (m_stCircleQuest[pQuestData->nCircleID-1].nCircleNumber < pCircleQuestData->nMaxQuestPerNum-1)
		{
			m_stCircleQuest[pQuestData->nCircleID-1].nCircleNumber++; 
		}
		else
		{
			m_stCircleQuest[pQuestData->nCircleID-1].nCircleNumber = 0;
			m_stCircleQuest[pQuestData->nCircleID-1].nCompleteCount++;
		}

		if (m_stCircleQuest[pQuestData->nCircleID-1].nCompleteCount < pCircleQuestData->nMaxCirclePerDay)
		{
			nRetCode = GenerateCircleQuest(pQuestData->nCircleID);
			LOG_PROCESS_ERROR(nRetCode);
		}
		else
		{	
			m_stCircleQuest[pQuestData->nCircleID-1].nQuestID = 0;
		}
	}
	else if (pQuestData->nQuestID >= REWARD_QUEST_START_ID && pQuestData->nQuestID < REWARD_QUEST_START_ID + MAX_REWARD_QUEST_COUNT)
	{
		INT32 nIndex = CDailyQuestMgr::GetInstance().GetIndexByQuestID(m_nRewardIndex, pQuestData->nQuestID);

		m_qwRewardAccepted &= ~((UINT64)1<<nIndex);
		m_qwRewardCompleted |= ((UINT64)1<<nIndex);

		if (m_nRewardQuestRemainCompleteTime > 0)
		{
			m_nRewardQuestRemainCompleteTime--;
		}
		else
		{
			LOG_PROCESS_ERROR(m_dwRewardBoughtTime > 0);
			m_dwRewardBoughtTime--;		
		}

		m_nRewardCompleteCount++;
		m_pOwner->GetAchievementList().AddVariable(avdRewardQuestCompleteCount, 1);
	}
	else
	{
		LOG_PROCESS_ERROR(FALSE);
	}

	// delete
	if (pQuestData->nOfferItemID != INVALID_OBJECT_ID)
	{
		pItemBag->DeleteItemId(pQuestData->nOfferItemID, pQuestData->nOfferItemCnt, ITEMLOG_COMPLETE_QUEST, TRUE, 0);
	}

	if (pQuestData->nOfferBuffID != INVALID_OBJECT_ID)
	{
		CAuraInstance* pAuraInstance = m_pOwner->GetFirstAura(pQuestData->nOfferBuffID);
		if (pAuraInstance)
		{
			m_pOwner->ReduceAuraStack(pAuraInstance, pAuraInstance->GetStackCount());
		}
	}

	for (INT32 nIndex = 0; nIndex < CHECK_KILL_PLAYER_CONDITION; nIndex++)
	{
		if (pQuestData->nCheckKillPlayerCount[nIndex] != 0)
		{
			m_bRecodeKillPlayer = FALSE;
			
			m_pOwner->GetAchievementList().SetVariable(avdKillPlayerLevelDuarion1, 0);
			m_pOwner->GetAchievementList().SetVariable(avdKillPlayerLevelDuarion2, 0);
			m_pOwner->GetAchievementList().SetVariable(avdKillPlayerLevelDuarion3, 0);
		}
	}

	// award
	if (pRewardData->nAwardMoneyType1 != MONEYTYPE_INVALID && pRewardData->nAwardMoneyAmount1 != 0)
	{
		m_pOwner->GetItemBag()->AddMoney(pRewardData->nAwardMoneyType1, pRewardData->nAwardMoneyAmount1, MONEYLOG_QUEST_REWARD, 0);

		CStatistic::GetInstance().OnAddMoney(m_pOwner, avdQuestMoneyTotal, pRewardData->nAwardMoneyType1, pRewardData->nAwardMoneyAmount1);
	}

	if (pRewardData->nAwardMoneyType2 != MONEYTYPE_INVALID && pRewardData->nAwardMoneyAmount2 != 0)
	{
		m_pOwner->GetItemBag()->AddMoney(pRewardData->nAwardMoneyType2, pRewardData->nAwardMoneyAmount2, MONEYLOG_QUEST_REWARD, 0);

		CStatistic::GetInstance().OnAddMoney(m_pOwner, avdQuestMoneyTotal, pRewardData->nAwardMoneyType2, pRewardData->nAwardMoneyAmount2);
	}

	if (pRewardData->nAwardExp)
	{
		m_pOwner->AddExp(pRewardData->nAwardExp, FALSE, FALSE);
	}

	if (pRewardData->nAwardBuffID)
	{
		CAura* pAura;
		CAuraInstance* pAuraInstance;

		pAura = CSpellConfig::GetInstance().FindAuraTemplate(pRewardData->nAwardBuffID);
		LOG_PROCESS_ERROR(pAura);

		pAuraInstance = m_pOwner->AppendAura(pAura, m_pOwner, m_pOwner->GetObjID(), NULL, 0, 0, 0, 0);
		LOG_PROCESS_ERROR(pAuraInstance);
	}

	if (pRewardData->nAwardReputationForceID != INVALID_FORCE_ID)
	{
		m_pOwner->GetReputation().ModifyValue(pRewardData->nAwardReputationForceID, pRewardData->nAwardReputation);
	}

	if (pRewardData->nAwardTitleID != INVALID_OBJECT_ID)
	{
		nRetCode = m_pOwner->GetTitle().AddTitle(pRewardData->nAwardTitleID);
		LOG_PROCESS_ERROR(nRetCode);
	}

	if (pRewardData->nActivity)
	{
		m_pOwner->AddActivity(pRewardData->nActivity);
	}

	for (INT32 nItemIndex = 0; nItemIndex < MAX_REWARD_PER_QUEST; nItemIndex++)
	{
		if (pRewardData->vecAwardItemID[nItemIndex] != INVALID_OBJECT_ID)
		{
			const INT32 item = pRewardData->vecAwardItemID[nItemIndex];
			nRetCode = pItemBag->AddItem(item, pRewardData->vecAwardItemCnt[nItemIndex], ITEMLOG_QUEST_REWARD, 0,
				ShouldBindWsQuestReward(nQuestID, false, nItemIndex, item));
			LOG_PROCESS_ERROR(nRetCode == errSuccess);
		}
	}

	for (INT32 nItemIndex = 0; nItemIndex < MAX_CONDITION_PER_QUEST; nItemIndex++)
	{
		if (pQuestData->nCheckItemID[nItemIndex] != INVALID_OBJECT_ID)
		{
			nRetCode = m_pOwner->GetItemBag()->DeleteItemId(
				pQuestData->nCheckItemID[nItemIndex], pQuestData->nCheckItemCount[nItemIndex], ITEMLOG_COMPLETE_QUEST, FALSE, 0);
			PROCESS_ERROR_RET_CODE(nRetCode == errSuccess, errQuestCheckItem);
		}
	}

	if (pRewardData->bNeedSelectAward)
	{
		nRetCode = pItemBag->AddItem(nSelectAwardItemTemplateID, nSelectAwardItemCount, ITEMLOG_QUEST_REWARD, 0,
			ShouldBindWsQuestReward(nQuestID, true, nSelectedAwardIdx, nSelectAwardItemTemplateID));
		LOG_PROCESS_ERROR(nRetCode == errSuccess);
	}

#ifndef _ROBOT
	nRetCode = CCliMessageHandler::GetInstance().DoCompleteQuest(m_pOwner, nQuestID);
	LOG_PROCESS_ERROR(nRetCode);
#endif

	if (pQuestData->nQuestID >= REWARD_QUEST_START_ID && pQuestData->nQuestID < REWARD_QUEST_START_ID + MAX_REWARD_QUEST_COUNT)
	{
		if (_IsRewardQuestAllCompleted())
		{
			nRetCode = GenerateRewardQuest();
			LOG_PROCESS_ERROR(nRetCode);
		}
	}

	if (pQuestData->nQuestType == qtEmegency)
	{
		m_nCompleteEmergencyQuestCount++;
		m_dwLastCompleteEmergencyQuestTime = CGameWorld::GetInstance().GetGameTime();
	}

    if(nQuestID==1684)m_pOwner->SetVariable(WsDg01VersionVariable,WsDg01CurrentVersion);

    if(WsEmergencyGuideSource(nQuestID)) {
        const int count=(std::max)(0,m_pOwner->GetVariable(WsEmergencyGuideProgress));
        // The authored objective is a milestone of two completions. Saturating
        // it preserves the native equality condition after a third success.
        if(count<2)m_pOwner->SetVariable(WsEmergencyGuideProgress,count+1);
    }

	if (m_pOwner->GetWsTalent().Activate(m_pOwner,nQuestID)) {
        CCliMessageHandler::GetInstance().DoTalentData(m_pOwner,TRUE,0);
        CCliMessageHandler::GetInstance().DoSyncRolePow(m_pOwner,m_pOwner);
    }
    CStatistic::GetInstance().OnCompleteQuest(m_pOwner, pQuestData);

    if (const auto* hunt=WsHunt(nQuestID);hunt && hunt->next) {
        const auto* next=CDataManager<QUEST_DATA>::GetInstance().GetData(hunt->next);
        // AutoStartNext is the authenticated completion of the previous node.
        // The Gate still accepts only the normal NPC/share request types.
        if (next && next->nPreQuestID1==nQuestID && CanAccept(next,qatItem,0)==errSuccess)
            Accept(next->nQuestID);
    }

#ifndef _ROBOT
    storyBusy=completing.prior;
    if(cqyh::story::Contains(nQuestID)||m_pOwner->GetLevel()>oldStoryLevel)
        ResumeMainStory(true);
    if(WsDg01Quest(nQuestID)||nQuestID==WsEmergencyGuideQuest||WsEmergencyGuideSource(nQuestID)) {
        // Save the actual quest removal/reward and its derived daily progress
        // together, including the native automatic-completion entry point.
        LOG_CHECK_ERROR(CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE));
    }
#endif

	nResult = errSuccess;
Exit0:
	return nResult;
}

INT32 CQuestList::CanAbandon(INT32 nQuestID)
{
    INT32 nResult = errUnknownError;
    INT32 nRetCode = 0;
    const QUEST_DATA* pQuestData = NULL;

    LOG_PROCESS_ERROR(m_pOwner);

    pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(nQuestID);
    LOG_PROCESS_ERROR(pQuestData);

    PROCESS_ERROR_RET_CODE(pQuestData->bCanAbandon, errQuestCanNotAbandon);

    return errSuccess;
Exit0:
    return nResult;
}

INT32 CQuestList::Abandon(INT32 nQuestID)
{
	INT32 nResult = errUnknownError;
	INT32 nRetCode = 0;
	const QUEST_DATA* pQuestData = NULL;
	ACCEPTED_QUEST_LIST::iterator it;
	CItemBag* pItemBag = m_pOwner->GetItemBag();

	LOG_PROCESS_ERROR(m_pOwner);
	pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(nQuestID);
	LOG_PROCESS_ERROR(pQuestData);

	// Call script
	if ( '\0' != pQuestData->szAbandonScriptName[0])
	{
		CLuaScript* poScript = CScriptMgr::GetInstance().FindScript(QUEST_SCRIPT_NAME);
		LOG_PROCESS_ERROR_RET_CODE(poScript, errQuestCannotFindScript);

		nRetCode = poScript->CallFunction(pQuestData->szAbandonScriptName, "o", m_pOwner, "CRole");
		LOG_PROCESS_ERROR(nRetCode);
	}

    it = _GetAcceptedQuest(nQuestID);
    if (_IsEmergencyQuest(nQuestID))
    {
        LOG_PROCESS_ERROR(!m_AcceptedEmergencyQuestList.empty());
        LOG_PROCESS_ERROR(it != m_AcceptedEmergencyQuestList.end());
    }
    else
    {
        LOG_PROCESS_ERROR(!m_AcceptedNormalQuestList.empty());
        LOG_PROCESS_ERROR(it != m_AcceptedNormalQuestList.end());
    }

	if (_IsEmergencyQuest(pQuestData->nQuestID))
	{
		m_AcceptedEmergencyQuestList.erase(it);
	}
	else
	{
		m_AcceptedNormalQuestList.erase(it);
	}

	if (pQuestData->nQuestID >= REWARD_QUEST_START_ID && pQuestData->nQuestID < REWARD_QUEST_START_ID + MAX_REWARD_QUEST_COUNT)
	{
		INT32 nIndex = CDailyQuestMgr::GetInstance().GetIndexByQuestID(m_nRewardIndex, pQuestData->nQuestID);
		LOG_PROCESS_ERROR(nIndex >= 0 && nIndex < MAX_REWARD_QUEST_COUNT_PER_GROUP);

		m_qwRewardAccepted &= ~((UINT64)1<<nIndex);
	}

	if (pQuestData->nOfferBuffID != INVALID_OBJECT_ID)
	{
		CAuraInstance* pAuraInstance = m_pOwner->GetFirstAura(pQuestData->nOfferBuffID);
		if (pAuraInstance)
		{
			m_pOwner->ReduceAuraStack(pAuraInstance, pAuraInstance->GetStackCount());
		}
	}

	if (pQuestData->nOfferItemID != INVALID_OBJECT_ID)
	{
		pItemBag->DeleteItemId(pQuestData->nOfferItemID, pQuestData->nOfferItemCnt, ITEMLOG_COMPLETE_QUEST, TRUE, 0);
	}

	for (INT32 nIndex = 0; nIndex < CHECK_KILL_PLAYER_CONDITION; nIndex++)
	{
		if (pQuestData->nCheckKillPlayerCount[nIndex] != 0)
		{
			m_bRecodeKillPlayer = FALSE;

			m_pOwner->GetAchievementList().SetVariable(avdKillPlayerLevelDuarion1, 0);
			m_pOwner->GetAchievementList().SetVariable(avdKillPlayerLevelDuarion2, 0);
			m_pOwner->GetAchievementList().SetVariable(avdKillPlayerLevelDuarion3, 0);
		}
	}

	// Clear the flag for an item recycling quest

	for (INT32 nCheckVarIndex = 0; nCheckVarIndex < MAX_CHECK_VAR_COUNT; nCheckVarIndex++)
	{
		if (pQuestData->nCheckVarID[nCheckVarIndex] != INVALID_VARIABLE_ID)
		{
			nRetCode = _ClearItemRecycleVariable();
			LOG_PROCESS_ERROR(nRetCode);
		}
	}

	m_pOwner->GetAchievementList().AddVariable(avdAbandonQuestCount, 1);

	nResult = errSuccess;
Exit0:
	return nResult;
}

BOOL CQuestList::DailyRefresh(void)
{
	INT32 nRetCode = 0;

    m_pOwner->SetVariable(WsEmergencyGuideProgress,0);

	for(INT32 nIndex = 0; nIndex < MAX_REPEAT_QUEST_COUNT; nIndex++)
	{
		const QUEST_DATA* pQuest = CDataManager<QUEST_DATA>::GetInstance().GetData(REPEAT_QUEST_START_ID + nIndex);
		if (pQuest == NULL || pQuest->eResetType != qttDay)
			continue;

		LOG_PROCESS_ERROR(pQuest->nQuestID >= REPEAT_QUEST_START_ID);
		m_byRepeatQuest[pQuest->nQuestID - REPEAT_QUEST_START_ID] = 0;
	}
	
	m_nRewardQuestRemainCompleteTime = MAX_REWARD_QUEST_DAILY_COMPLETE_COUNT;
    m_nRewardQuestRemainCompleteTime += g_GWConfig.VIPData[m_pOwner->GetVIPLevel()].nRewardQuestCount;

	m_pOwner->GetAchievementList().SetVariable(avdRewardQuestCompleteCount, 0);
	m_dwRewardBoughtTime = 0;

	// reward quest
	if (m_pOwner->GetLevel() >= GENERATE_REWARD_QUEST_LEVEL)
	{
		GenerateRewardQuest();
		m_nRewardCompleteCount = 0;
		m_nDailyRewwardBoughtTime = 0;
	}
	
	// circle quest
	if (m_pOwner->GetLevel() >= GENERATE_CIRCLE_QUEST_LEVEL)
	{
		for (INT32 nIndex = 1; nIndex <= MAX_CIRCLE_COUNT; nIndex++)
		{
			const CIRCLE_QUEST_DATA* pCircleData = CDataManager<CIRCLE_QUEST_DATA>::GetInstance().GetData(MAKE_CIRCLE_QUEST_KEY(nIndex, 1, m_pOwner->GetLevel()));
			
 			if (pCircleData)
 			{
 				if (pCircleData->nResetTime == 1)
 				{
 					memset(&m_stCircleQuest[nIndex-1], 0, sizeof(m_stCircleQuest[nIndex-1]));
 					GenerateCircleQuest(nIndex);
 				}
 			}
		}

		m_dwCircleIndex = m_pOwner->GetLevel() / CIRCLE_QUEST_LEVEL_PER_GRADE;
	}

#ifndef _ROBOT
	nRetCode = CCliMessageHandler::GetInstance().DoSyncQuestList(m_pOwner);
	LOG_PROCESS_ERROR(nRetCode);
#endif

	return TRUE;
Exit0:
	return FALSE;
}

BOOL CQuestList::WeeklyRefresh(void)
{
	for (INT32 nIndex = 0; nIndex < MAX_REPEAT_QUEST_COUNT; nIndex++)
	{
		const QUEST_DATA* pQuest = CDataManager<QUEST_DATA>::GetInstance().GetData(REPEAT_QUEST_START_ID + nIndex);
		if (pQuest == NULL || pQuest->eResetType != qttWeek)
			continue;

		LOG_PROCESS_ERROR(pQuest->nQuestID >= REPEAT_QUEST_START_ID);
		m_byRepeatQuest[pQuest->nQuestID - REPEAT_QUEST_START_ID] = 0;
	}

	return TRUE;
Exit0:
	return FALSE;
}

const ACCEPTED_QUEST* CQuestList::GetAcceptedQuest(INT32 nQuestID)
{
	ACCEPTED_QUEST_LIST::iterator it = _GetAcceptedQuest(nQuestID);

	if (_IsEmergencyQuest(nQuestID))
	{
		PROCESS_ERROR(!m_AcceptedEmergencyQuestList.empty());
		PROCESS_ERROR(it != m_AcceptedEmergencyQuestList.end());
	}
	else
	{
		PROCESS_ERROR(!m_AcceptedNormalQuestList.empty());
		PROCESS_ERROR(it != m_AcceptedNormalQuestList.end());
	}

	return &(*it);
Exit0:
	return NULL;
}

BOOL CQuestList::IsQuestCompleted(INT32 nQuestID)
{
	if (const auto* milestone=cqyh::quests::FindExtendedMilestone(nQuestID))
		return m_pOwner && m_pOwner->GetVariable(milestone->persisted) > 0;
	if (nQuestID >= 0 && nQuestID < MAX_NORMAL_QUEST_COUNT)
	{
		return (m_byNormalQuest[nQuestID /  8] & (1 << (nQuestID % 8))) > 0;
	}
	else if (nQuestID >= REPEAT_QUEST_START_ID && nQuestID < REPEAT_QUEST_START_ID + MAX_REPEAT_QUEST_COUNT)
	{
		return m_byRepeatQuest[nQuestID - REPEAT_QUEST_START_ID] > 0;
	}

	return FALSE;
}

BOOL CQuestList::CheckNpc(INT32 nNpcTemplateID, INT32 nAcceptType)
{
	CNpc* pNpc = NULL;
	INT64 llInteractDistance = 0;

	if (nAcceptType == qatEmegency)
	{
		llInteractDistance = g_GWConfig.nEmergencyNpcInteractDistance* POINT_PER_CM;

		pNpc = CGameWorld::GetInstance().FindNpc(nNpcTemplateID);
		PROCESS_ERROR(pNpc);
	}
	else
	{
		llInteractDistance = g_GWConfig.nNpcInteractDistance * POINT_PER_CM;

		pNpc = CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
		PROCESS_ERROR(pNpc);

		PROCESS_ERROR(pNpc->GetNpcData() && pNpc->GetNpcData()->nTemplateID == nNpcTemplateID);
	}

	LOG_PROCESS_ERROR(m_pOwner);
	PROCESS_ERROR(pNpc->GetScene() == m_pOwner->GetScene());
	PROCESS_ERROR(pNpc->GetNpcData());
	PROCESS_ERROR(pNpc->GetDistance3D(m_pOwner) < llInteractDistance * llInteractDistance);

	return TRUE;
Exit0:
	return FALSE;
}

void CQuestList::SetQuestFailed(const ACCEPTED_QUEST* pAcceptedQuest)
{
	INT32 nRetCode = 0;

	LOG_PROCESS_ERROR(pAcceptedQuest);

	((ACCEPTED_QUEST*)pAcceptedQuest)->dwAcceptTime = 0;

#ifndef _ROBOT
	nRetCode = CCliMessageHandler::GetInstance().DoSetQuestFailed(m_pOwner, pAcceptedQuest->nQuestID);
	LOG_CHECK_ERROR(nRetCode);
#endif  // _ROBOT

Exit0:
	return;
}


void CQuestList::SetVariable(const ACCEPTED_QUEST* pAcceptedQuest, INT32 nIndex, INT32 nValue)
{
	INT32 nRetCode = 0;

	LOG_PROCESS_ERROR(pAcceptedQuest);
	LOG_PROCESS_ERROR(nIndex >= 0 && nIndex < MAX_VARIABLE_PER_QUEST);

	((ACCEPTED_QUEST*)pAcceptedQuest)->nVariable[nIndex] = nValue;

#ifndef _ROBOT
	nRetCode = CCliMessageHandler::GetInstance().DoUpdateQuestVariable(m_pOwner, nIndex, nValue, pAcceptedQuest->nQuestID);
	LOG_CHECK_ERROR(nRetCode);
#endif  // _ROBOT
Exit0:
	return;
}

BOOL CQuestList::GetAcceptedQuestBegin()
{
	m_AcceptedQuest.clear();

	for (ACCEPTED_QUEST_LIST::iterator Iter = m_AcceptedNormalQuestList.begin(); Iter != m_AcceptedNormalQuestList.end(); Iter++)
	{
		m_AcceptedQuest.push_back(*Iter);
	}

	for (ACCEPTED_QUEST_LIST::iterator Iter = m_AcceptedEmergencyQuestList.begin(); Iter != m_AcceptedEmergencyQuestList.end(); Iter++)
	{
		m_AcceptedQuest.push_back(*Iter);
	}

	return TRUE;
}

INT32 CQuestList::GetNextAcceptedQuest()
{
	INT32 nQuestID = 0;

	if (m_AcceptedQuest.empty())
	{
		return INVALID_QUEST_ID;
	}
	else
	{
		ACCEPTED_QUEST* pAcceptedQuest = &m_AcceptedQuest.front();
		nQuestID = pAcceptedQuest->nQuestID;

		m_AcceptedQuest.pop_front();

		return nQuestID;
	}
}

INT32 CQuestList::GetRandomAcceptedQuest()
{
	INT32 nQuestID = INVALID_QUEST_ID;

	std::list<INT32> QuestList;

	if (!m_AcceptedNormalQuestList.empty())
	{
		for (ACCEPTED_QUEST_LIST::iterator Iter = m_AcceptedNormalQuestList.begin(); Iter != m_AcceptedNormalQuestList.end(); Iter++)
		{
			QuestList.push_back(Iter->nQuestID);
		}
	}

	if (!m_AcceptedEmergencyQuestList.empty())
	{
		for (ACCEPTED_QUEST_LIST::iterator Iter = m_AcceptedEmergencyQuestList.begin(); Iter != m_AcceptedEmergencyQuestList.end(); Iter++)
		{
			QuestList.push_back(Iter->nQuestID);
		}
	}

	if (QuestList.size() > 0)
	{
		INT32 nRankNum = g_Random(QuestList.size());
		INT32 nCount = 0;

		for (std::list<INT32>::iterator Iter = QuestList.begin(); Iter != QuestList.end(); Iter++, nCount++)
		{
			if (nCount >= nRankNum)
			{
				nQuestID = *Iter;
				break;
			}
		}
	}

	return nQuestID;
}

/******************************** special ***********************************/

void CQuestList::OnKillDoodad(UINT32 dwDoodadId)
{
	INT32 nRetCode = 0;

	PROCESS_SUCCESS(m_AcceptedNormalQuestList.empty() && m_AcceptedEmergencyQuestList.empty());

	for (ACCEPTED_QUEST_LIST::iterator it = m_AcceptedNormalQuestList.begin();
		it != m_AcceptedNormalQuestList.end(); ++it)
	{
		const QUEST_DATA* pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(it->nQuestID);
		LOG_PROCESS_ERROR(pQuestData);

		for (INT32 nIndex = 0; nIndex < MAX_CONDITION_PER_QUEST; nIndex++)
		{
			if (pQuestData->nCheckKillDoodadID[nIndex] == dwDoodadId)
			{
				if (it->nKillDoodadCount[nIndex] < pQuestData->nCheckKillDoodadCnt[nIndex])
				{
					it->nKillDoodadCount[nIndex]++;
#ifndef _ROBOT
					nRetCode = CCliMessageHandler::GetInstance().DoUpdateKillDoodadCount(
						m_pOwner, nIndex, it->nKillDoodadCount[nIndex], pQuestData->nQuestID);
					LOG_CHECK_ERROR(nRetCode);
#endif
				}
			}
		}
	}

	for (ACCEPTED_QUEST_LIST::iterator it = m_AcceptedEmergencyQuestList.begin();
		it != m_AcceptedEmergencyQuestList.end(); ++it)
	{
		const QUEST_DATA* pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(it->nQuestID);
		LOG_PROCESS_ERROR(pQuestData);

		for (INT32 nIndex = 0; nIndex < MAX_CONDITION_PER_QUEST; nIndex++)
		{
			if (pQuestData->nCheckKillDoodadID[nIndex] == dwDoodadId)
			{
				if (it->nKillDoodadCount[nIndex] < pQuestData->nCheckKillDoodadCnt[nIndex])
				{
					it->nKillDoodadCount[nIndex]++;
#ifndef _ROBOT
					nRetCode = CCliMessageHandler::GetInstance().DoUpdateKillDoodadCount(
						m_pOwner, nIndex, it->nKillDoodadCount[nIndex], pQuestData->nQuestID);
					LOG_CHECK_ERROR(nRetCode);
#endif
				}
			}
		}
	}

Exit1:
Exit0:
	return;
}

void CQuestList::OnKillNpc(CNpc* pNpc)
{
    bool juniorHuntChanged=false;
	INT32 nRetCode = 0;

	LOG_PROCESS_ERROR(m_pOwner);
	LOG_PROCESS_ERROR(pNpc);
	LOG_PROCESS_ERROR(pNpc->GetNpcData());

	for (ACCEPTED_QUEST_LIST::iterator it = m_AcceptedNormalQuestList.begin();
		it != m_AcceptedNormalQuestList.end(); ++it)
	{
		const QUEST_DATA* pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(it->nQuestID);
		LOG_PROCESS_ERROR(pQuestData);

		// These client objectives count the same monster templates only in
		// the named map. The native quest schema has no CheckKillNpcMap field.
		INT32 objectiveScene = 0;
		switch (pQuestData->nQuestID)
		{
		case 404: case 10000092: objectiveScene = 102; break;
		case 455: case 458: objectiveScene = 113; break;
		case 10000226: objectiveScene = 106; break;
		case 10000121: case 10000122: case 10000141: case 10000142:
			objectiveScene = 123;
			break;
		}
		CScene* scene = pNpc->GetScene();
		if (objectiveScene && (!scene || scene->GetSceneTempID() != objectiveScene))
			continue;

        const auto* hunt=WsHunt(pQuestData->nQuestID);
        static_assert(MAX_CONDITION_PER_QUEST==4);
		for (INT32 nIndex = 0; nIndex < MAX_CONDITION_PER_QUEST; nIndex++)
		{
            const int huntMap=hunt ? hunt->objectiveMaps[nIndex] : 0;
            if (huntMap && (!scene || scene->GetSceneTempID()!=huntMap))
                continue;
			if (pQuestData->nCheckKillNpcID[nIndex] == pNpc->GetNpcData()->nTemplateID ||
				(pQuestData->nCheckKillNpcGroupID[nIndex] != 0 &&
				pQuestData->nCheckKillNpcGroupID[nIndex] == pNpc->GetNpcData()->nGroupID))
			{
				if (it->nKillNpcCount[nIndex] < pQuestData->nCheckKillNpcCnt[nIndex])
				{
					if ((pQuestData->nQuestType != qtMaster) || m_pOwner->HasMasterRelationshipInTeam())
					{
						it->nKillNpcCount[nIndex]++;
                        if(it->nQuestID>=1901 && it->nQuestID<=1907)juniorHuntChanged=true;

#ifndef _ROBOT
						nRetCode = CCliMessageHandler::GetInstance().DoUpdateKillNpcCount(
							m_pOwner, nIndex, it->nKillNpcCount[nIndex], pQuestData->nQuestID);
						LOG_CHECK_ERROR(nRetCode);
#endif
					}
				}
			}


			if (pQuestData->nCheckKillItemNpcID[nIndex] == pNpc->GetNpcData()->nTemplateID)
			{
				INT32 nRandomNum = 	g_Random(RATE_MAX);
				if (nRandomNum >= pQuestData->nCheckKillItemNpcRate[nIndex])
				{
					it->nCheckItemCount[nIndex]++;
#ifndef _ROBOT
					nRetCode = CCliMessageHandler::GetInstance().DoUpdateKillItemNpcCount(
						m_pOwner, nIndex, it->nCheckItemCount[nIndex], pQuestData->nQuestID);
					LOG_CHECK_ERROR(nRetCode);
#endif
				}
			}
		}
	}

	for (ACCEPTED_QUEST_LIST::iterator it = m_AcceptedEmergencyQuestList.begin();
		it != m_AcceptedEmergencyQuestList.end(); ++it)
	{
		const QUEST_DATA* pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(it->nQuestID);
		LOG_PROCESS_ERROR(pQuestData);

		for (INT32 nIndex = 0; nIndex < MAX_CONDITION_PER_QUEST; nIndex++)
		{
			if (pQuestData->nCheckKillNpcID[nIndex] == pNpc->GetNpcData()->nTemplateID ||
				(pQuestData->nCheckKillNpcID[nIndex] > MAX_NPC_ID && pQuestData->nCheckKillNpcID[nIndex] == pNpc->GetNpcData()->nGroupID) ||
				(pQuestData->nCheckKillNpcGroupID[nIndex] != 0 && pQuestData->nCheckKillNpcGroupID[nIndex] == pNpc->GetNpcData()->nGroupID))
			{
				if (it->nKillNpcCount[nIndex] < pQuestData->nCheckKillNpcCnt[nIndex])
				{
					if ((pQuestData->nQuestType != qtMaster) || m_pOwner->HasMasterRelationshipInTeam())
					{
						it->nKillNpcCount[nIndex]++;
#ifndef _ROBOT
						nRetCode = CCliMessageHandler::GetInstance().DoUpdateKillNpcCount(
							m_pOwner, nIndex, it->nKillNpcCount[nIndex], pQuestData->nQuestID);
						LOG_CHECK_ERROR(nRetCode);
#endif
					}
				}
			}
		}
	}

#ifndef _ROBOT
    // Complete erases the accepted row and may append its successor.
    // Wait until both kill loops finish so this kill cannot count twice.
    if(juniorHuntChanged)FinishReadyJuniorHunt(*this,m_pOwner);
#endif
Exit0:
	return;
}

void CQuestList::OnKillPlayer(INT32 nPlayerLevel, CAuraList* pAuraList)
{
	INT32 nRetCode = 0;

	LOG_PROCESS_ERROR(pAuraList);

	for (ACCEPTED_QUEST_LIST::iterator it = m_AcceptedNormalQuestList.begin(); it != m_AcceptedNormalQuestList.end(); ++it)
	{
		nRetCode = _CheckKillPlayer(&(*it), nPlayerLevel, pAuraList);
		LOG_PROCESS_ERROR(nRetCode);
	}

	for (ACCEPTED_QUEST_LIST::iterator it = m_AcceptedEmergencyQuestList.begin(); it != m_AcceptedEmergencyQuestList.end(); ++it)
	{
		nRetCode = _CheckKillPlayer(&(*it), nPlayerLevel, pAuraList);
		LOG_PROCESS_ERROR(nRetCode);
	}

	return;
Exit0:
	return;
}

INT32 CQuestList::GetRequireItemCount(INT32 nItemID)
{
	INT32 nRequireCount = 0;

// 	LOG_PROCESS_ERROR(nItemID != 0);
// 
// 	for (ACCEPTED_QUEST_LIST::const_iterator it = m_AcceptedNormalQuestList.begin(); it != m_AcceptedNormalQuestList.end(); ++it)
// 	{
// 		const QUEST_DATA* pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(it->nQuestID);
// 		if (pQuestData == NULL)
// 			continue;
// 
// 		for (INT32 nItemIndex = 0; nItemIndex < MAX_CONDITION_PER_QUEST; nItemIndex++)
// 		{
// 			if (pQuestData->nCheckItemID[nItemIndex] == nItemID && nRequireCount < pQuestData->nCheckItemCnt[nItemIndex])
// 				nRequireCount = pQuestData->nCheckItemCnt[nItemIndex];
// 		}
// 	}
// 
// 	for (ACCEPTED_QUEST_LIST::const_iterator it = m_AcceptedEmergencyQuestList.begin(); it != m_AcceptedEmergencyQuestList.end(); ++it)
// 	{
// 		const QUEST_DATA* pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(it->nQuestID);
// 		if (pQuestData == NULL)
// 			continue;
// 
// 		for (INT32 nItemIndex = 0; nItemIndex < MAX_CONDITION_PER_QUEST; nItemIndex++)
// 		{
// 			if (pQuestData->nCheckItemID[nItemIndex] == nItemID && nRequireCount < pQuestData->nCheckItemCnt[nItemIndex])
// 				nRequireCount = pQuestData->nCheckItemCnt[nItemIndex];
// 		}
// 	}
// 
// Exit0:
	return nRequireCount;
}

BOOL CQuestList::_CheckType(INT32 nQuestType)
{
	INT32 nRetCode = 0;

	switch(nQuestType)
	{
	case qtReward:
		LOG_PROCESS_ERROR(m_dwRewardBoughtTime + m_nRewardQuestRemainCompleteTime > 0);
		break;
	default:
		break;
	}

	return TRUE;
Exit0:
	return FALSE;
}

CQuestList::ACCEPTED_QUEST_LIST::iterator CQuestList::_GetAcceptedQuest(INT32 nQuestID)
{
	if (_IsEmergencyQuest(nQuestID))
	{
		for (ACCEPTED_QUEST_LIST::iterator it = m_AcceptedEmergencyQuestList.begin(); 
			it != m_AcceptedEmergencyQuestList.end(); ++it)
		{
			if (it->nQuestID == nQuestID)
			{
				return it;
			}
		}

		return m_AcceptedEmergencyQuestList.end();
	}
	else
	{
		for (ACCEPTED_QUEST_LIST::iterator it = m_AcceptedNormalQuestList.begin(); 
			it != m_AcceptedNormalQuestList.end(); ++it)
		{
			if (it->nQuestID == nQuestID)
			{
				return it;
			}
		}

		return m_AcceptedNormalQuestList.end();
	}
}

BOOL CQuestList::_CheckVariable(const ACCEPTED_QUEST* pAcceptedQuest, INT32 nVariableID, INT32 nValue)
{
	INT32 nIndex = GetVarIndexFromID(nVariableID);

	LOG_PROCESS_ERROR(m_pOwner);

	switch (GetVarTypeFromID(nVariableID))
	{
	case vtRole:
	case vtItemRecycle:
#ifndef _ROBOT
        if (pAcceptedQuest && nIndex==710 && (pAcceptedQuest->nQuestID==10000227 || pAcceptedQuest->nQuestID==10000228))
            return cqyh::island_faction::CanAcceptDaily(m_pOwner,pAcceptedQuest->nQuestID) &&
                cqyh::island_faction::DailyContribution(m_pOwner)>=nValue;
#endif
        // Brotherhood friendship is cumulative, not an exact-value trigger.
        if(pAcceptedQuest && nIndex==1067 && pAcceptedQuest->nQuestID>=2035 && pAcceptedQuest->nQuestID<=2037)
            return m_pOwner->GetVariable(nIndex)>=nValue;
        // The guide is a milestone, while the real daily fortune counter keeps growing.
        if (pAcceptedQuest && pAcceptedQuest->nQuestID==1571 && nIndex==664)
            return m_pOwner->GetVariable(nIndex)>=nValue;
		PROCESS_ERROR(m_pOwner->GetVariable(nIndex) == nValue);
		break;
	case vtQuest:
		LOG_PROCESS_ERROR(pAcceptedQuest);
		PROCESS_ERROR(GetVariable(pAcceptedQuest, nIndex) == nValue);
		break;
	case vtScene:
		LOG_PROCESS_ERROR(m_pOwner->GetScene());
		PROCESS_ERROR(m_pOwner->GetScene()->GetVariable(nIndex) == nValue);
		break;
	case vtGuild:
		break;
	case vtClient:
		{
			// modified by zhangrui05
			// To conserve client variables, the client stores ECVT_Quest variables as bits; nValue identifies the bit, so check it bitwise
			// The UI bit is a projection, never proof of a successful equip.
#ifndef _ROBOT
            if (pAcceptedQuest && pAcceptedQuest->nQuestID == cqyh::starter_weapon::Quest &&
                nIndex == cqyh::starter_weapon::Index && nValue == cqyh::starter_weapon::Bit)
                return cqyh::starter_weapon::Worn(m_pOwner);
#endif
            PROCESS_ERROR((m_pOwner->GetClientVariable(nIndex) & (1 << nValue)) > 0);
		}
		break;
	default:
		LOG_PROCESS_ERROR(FALSE);
		break;
	}

	return TRUE;
Exit0:
	return FALSE;
}

const QUEST_REWARD_DATA* CQuestList::_GetQuestReward(const QUEST_DATA* pQuestData)
{
	INT32 nRetCode = 0;
	INT32 nResult = errUnknownError;
	const QUEST_REWARD_DATA* pRewardData = NULL;

	LOG_PROCESS_ERROR(m_pOwner);
	LOG_PROCESS_ERROR(pQuestData);	

	if (pQuestData->nQuestID >= CIRCLE_QUEST_START_ID && pQuestData->nQuestID < CIRCLE_QUEST_START_ID + MAX_CIRCLE_QUEST_COUNT)
	{
		INT32 nRewardIndex = 0;
		const CIRCLE_QUEST_DATA *pCircleQuestData = NULL;

		LOG_PROCESS_ERROR((pQuestData->nCircleID > 0) &&(pQuestData->nCircleID <= MAX_CIRCLE_QUEST_COUNT));

		pCircleQuestData =  CDataManager<CIRCLE_QUEST_DATA>::GetInstance().GetData(MAKE_CIRCLE_QUEST_KEY(pQuestData->nCircleID, 
			(m_stCircleQuest[pQuestData->nCircleID-1].nCompleteCount+1), m_pOwner->GetLevel()));
		LOG_PROCESS_ERROR(pCircleQuestData);

		nRewardIndex = m_stCircleQuest[pQuestData->nCircleID-1].nCircleNumber;
		LOG_PROCESS_ERROR(nRewardIndex >= 0 && nRewardIndex < MAX_QUEST_PER_CIRCLE);

		const CIRCLE_REWARD_DATA* pReward = CDataManager<CIRCLE_REWARD_DATA>::GetInstance().GetData(pCircleQuestData->nRewardGroupID[nRewardIndex]);
		LOG_PROCESS_ERROR(pReward);

		pRewardData = &(pReward->stQuestRewardData);
	}
	else
	{
		pRewardData = &(pQuestData->stRewardData);
	}

	return pRewardData;
Exit0:
	return NULL;
}

BOOL CQuestList::_CheckKillPlayer(ACCEPTED_QUEST* pAcceptQuest, INT32 nPlayerLevel, CAuraList* pAuraList)
{
	INT32 nRetCode = 0;

	const QUEST_DATA* pQuestData = NULL;

	LOG_PROCESS_ERROR(pAcceptQuest);
		
	pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(pAcceptQuest->nQuestID);
	LOG_PROCESS_ERROR(pQuestData);

	for(INT32 nIndex = 0; nIndex < CHECK_KILL_PLAYER_CONDITION; nIndex++)
	{
		if ((pQuestData->nCheckKillPlayerCount[nIndex] != 0) && (pQuestData->nCheckKillPlayerLevlStart[nIndex] <= nPlayerLevel) && (pQuestData->nCheckKillPlayerLevlEnd[nIndex] >= nPlayerLevel))
		{
			pAcceptQuest->nKillPlayerCount[nIndex]++;

#ifndef _ROBOT
			nRetCode = CCliMessageHandler::GetInstance().DoUpdateKillPlayerCount(
				m_pOwner, nIndex, pAcceptQuest->nKillPlayerCount[nIndex], pAcceptQuest->nQuestID);
			LOG_CHECK_ERROR(nRetCode);
#endif
		}

		if (pQuestData->nCheckKillBufPlayerBufID[nIndex] != 0)
		{
			LOG_PROCESS_ERROR(pAuraList);

			for (INT32 nEffect = auetNone; nEffect < auetTotal; nEffect++)
			{
				CAuraInstance* pAuraInstance = pAuraList->BeginAura(nEffect);
				while(pAuraInstance)
				{
					if (pAuraInstance->GetID() == pQuestData->nCheckKillBufPlayerBufID[nIndex])
					{
						pAcceptQuest->nKillBufPlayerCount[nIndex]++;
#ifndef _ROBOT
						nRetCode = CCliMessageHandler::GetInstance().DoUpdateKillBufPlayerCount(m_pOwner, pAcceptQuest->nQuestID, pAcceptQuest->nKillBufPlayerCount[nIndex]);
						LOG_PROCESS_ERROR(nRetCode);
#endif

						break;
					}

					pAuraInstance = pAuraList->NextAura(nEffect, pAuraInstance);
				}
			}
		}
	}

	return TRUE;
Exit0:
	return FALSE;
}

BOOL CQuestList::_SetItemRecycleVariable(INT32 nVariableID)
{
	INT32 nIndex = GetVarIndexFromID(nVariableID);

	switch (GetVarTypeFromID(nVariableID))
	{
	case vtRole:
	case vtQuest:
	case vtScene:
	case vtGuild:
	case vtClient:
		break;
	case vtItemRecycle:
		m_nItemRecycleVarIndex = nIndex;
		break;
	default:
		LOG_PROCESS_ERROR(FALSE);
		break;
	}

	return TRUE;
Exit0:
	return FALSE;
}

BOOL CQuestList::_ClearItemRecycleVariable()
{
	m_nItemRecycleVarIndex = 0;
	return TRUE;
}

ACCEPTED_QUEST* CQuestList::Begin()
{
	m_AcceptIteratQuestList.clear();

	for (ACCEPTED_QUEST_LIST::iterator iter = m_AcceptedNormalQuestList.begin(); iter != m_AcceptedNormalQuestList.end(); iter++)
	{
		m_AcceptIteratQuestList.push_back(*iter);
	}

	for (ACCEPTED_QUEST_LIST::iterator iter = m_AcceptedEmergencyQuestList.begin(); iter != m_AcceptedEmergencyQuestList.end(); iter++)
	{
		m_AcceptIteratQuestList.push_back(*iter);
	}


    m_AcceptedQuestCursor = m_AcceptIteratQuestList.begin();
    LOG_PROCESS_ERROR(m_AcceptedQuestCursor != m_AcceptIteratQuestList.end());

    return &(*m_AcceptedQuestCursor);
Exit0:
    return NULL;
}

const ACCEPTED_QUEST* CQuestList::Next()
{
    ++m_AcceptedQuestCursor;
    PROCESS_ERROR(m_AcceptedQuestCursor != m_AcceptIteratQuestList.end());

    return &(*m_AcceptedQuestCursor);
Exit0:
    return NULL;
}

/*********************** circle quest *****************************************/

INT32 CQuestList::GenerateCircleQuest(INT32 nCircleID)
{
	INT32 nRetCode = 0;

	LOG_PROCESS_ERROR(m_pOwner);
	LOG_PROCESS_ERROR(nCircleID > 0 && nCircleID <= MAX_CIRCLE_QUEST_COUNT);

	m_stCircleQuest[nCircleID-1].nQuestID = CCIRCLE_QUEST_MGR::GetInstance().GetRandomCircleQuest(nCircleID, m_pOwner->GetLevel()/5);

#ifndef _ROBOT
		nRetCode = CCliMessageHandler::GetInstance().DoNotifyNextCircleQuest(m_pOwner, nCircleID, m_stCircleQuest[nCircleID-1].nQuestID);
		LOG_PROCESS_ERROR(nRetCode);
#endif // _ROBOT

	return TRUE;
Exit0:
	return FALSE;
}

INT32 CQuestList::GetCircleQuestID(INT32 nCircleID)
{
	INT32 nRetCode = 0;

	LOG_PROCESS_ERROR(m_pOwner);
	LOG_PROCESS_ERROR(nCircleID > 0 && nCircleID <= MAX_CIRCLE_QUEST_COUNT);

	return m_stCircleQuest[nCircleID-1].nQuestID;
Exit0:
	return INVALID_QUEST_ID;
}

/*********************** reward quest *****************************************/

INT32 CQuestList::GenerateRewardQuest(void)
{
	INT32 nRetCode = 0;
	INT32 nQuestCount = 0;
	std::vector<INT32> available;
	
	ACCEPTED_QUEST_LIST::iterator Iter;	

	LOG_PROCESS_ERROR(m_pOwner);

	m_qwRewardQuest = 0;
	m_qwRewardAccepted = 0;
	m_qwRewardCompleted = 0;

	// Account for level-up changing the index by counting accepted but incomplete quests
	for (Iter = m_AcceptedNormalQuestList.begin(); Iter != m_AcceptedNormalQuestList.end(); Iter++)
	{
		const QUEST_DATA* pQuestData = CDataManager<QUEST_DATA>::GetInstance().GetData(Iter->nQuestID);
		LOG_PROCESS_ERROR(pQuestData);

		if (pQuestData->nQuestType == qtReward)
		{
			INT32 nIndex = CDailyQuestMgr::GetInstance().GetIndexByQuestID(m_nRewardIndex, pQuestData->nQuestID);
			if (nIndex>=0 && nIndex<MAX_REWARD_QUEST_COUNT_PER_GROUP)
			{
				m_qwRewardQuest |= ((UINT64)1<<nIndex);
				m_qwRewardAccepted |= ((UINT64)1<<nIndex);
				nQuestCount++;
			}
		}
	}
	
	// Pending quests still use the original bracket's persisted mask indices.
	if (nQuestCount == 0)
	{
		m_nRewardIndex = CDailyQuestMgr::GetInstance().SelectPage(m_pOwner->GetLevel()/5);
	}

	for (INT32 index = 0; index < CDailyQuestMgr::GetInstance().GetQuestCount(m_nRewardIndex); ++index)
	{
		if (!(m_qwRewardQuest & (UINT64{1} << index)))
			available.push_back(index);
	}
	while (nQuestCount < MAX_REWARD_QUEST_COUNT_PER_ROLE && !available.empty())
	{
		const INT32 choice = g_Random(static_cast<INT32>(available.size()));
		m_qwRewardQuest |= UINT64{1} << available[choice];
		available[choice] = available.back();
		available.pop_back();
		++nQuestCount;
	}

#ifndef _ROBOT
	nRetCode = CCliMessageHandler::GetInstance().DoSyncDailyQuest(m_pOwner, TRUE);
	LOG_PROCESS_ERROR(nRetCode);
#endif // _ROBOT

	return TRUE;
Exit0:
	return FALSE;
}

INT32 CQuestList::BuyRewardBoughtTime(INT32 nRewardBoughtTime)
{
	INT32 nRetCode = 0;
	INT32 nResult = errUnknownError;

	INT32 nTotalCost = 0;

	LOG_PROCESS_ERROR(m_pOwner);
	LOG_PROCESS_ERROR_RET_CODE((m_nDailyRewwardBoughtTime + nRewardBoughtTime) <= MAX_REWARD_QUEST_DAILY_COMPLETE_TIME, errQuestRewardBoughtTimeUp);
	
	for (INT32 nIndex = (m_nDailyRewwardBoughtTime +1); nIndex <= (m_nDailyRewwardBoughtTime + nRewardBoughtTime); nIndex++)
	{
		const REWARD_QUEST_MONEY_COST_DATA* pMoneyCostData = CDataManager<REWARD_QUEST_MONEY_COST_DATA>::GetInstance().GetData(nIndex);
		LOG_PROCESS_ERROR(pMoneyCostData);

		nTotalCost += pMoneyCostData->nMoneyCost;
	}

	LOG_PROCESS_ERROR_RET_CODE((m_pOwner->GetItemBag()->GetMoney(MONEYTYPE_02) >= nTotalCost), errNotEnoughMoney);

	nRetCode = m_pOwner->GetItemBag()->SubMoney(MONEYTYPE_02, nTotalCost, MONEYLOG_DAILY_QUEST_BUY_COMPLETE_TIME, 0);
	LOG_PROCESS_ERROR_RET_CODE(nRetCode == errSuccess, nRetCode);

	m_dwRewardBoughtTime += nRewardBoughtTime;
	m_nDailyRewwardBoughtTime += nRewardBoughtTime;

	m_pOwner->GetAchievementList().AddVariable(avdBuyRewardQuestCompleteCount, nRewardBoughtTime);

#ifndef _ROBOT
	nRetCode = CCliMessageHandler::GetInstance().DoDailyQuestCompleteTimeChange(m_pOwner, m_dwRewardBoughtTime );
	LOG_PROCESS_ERROR(nRetCode);
#endif

	return errSuccess;
Exit0:
	return nResult;
}

BOOL CQuestList::_IsRewardQuestAllCompleted(void)
{
	INT32 nRetCode = 0;

	for (INT32 nIndex = 0; nIndex < MAX_REWARD_QUEST_COUNT_PER_GROUP; nIndex++)
	{
		if (m_qwRewardQuest & ((UINT64)1<<nIndex))
		{
			 PROCESS_ERROR((m_qwRewardCompleted & ((UINT64)1<<nIndex)));
		}
	}

	return TRUE;
Exit0:
	return FALSE;
}

INT32 CQuestList::_GetAcceptedRewardQuestCount(void)
{
	INT32 nCount = 0;

	for (INT32 nIndex = 0; nIndex < MAX_REWARD_QUEST_COUNT_PER_GROUP; nIndex++)
	{
		if (m_qwRewardAccepted & ((UINT64)1<<nIndex))
		{
			nCount++;
		}
	}

	return nCount;
}
