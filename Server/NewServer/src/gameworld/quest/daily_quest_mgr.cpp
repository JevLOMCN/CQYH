#include "stdafx.h"
#include "daily_quest_mgr.h"
#include "game_world.h"

CDailyQuestMgr CDailyQuestMgr::ms_Instance;

CDailyQuestMgr::CDailyQuestMgr()
{
	memset(m_DailyQuestGroup, 0, sizeof(m_DailyQuestGroup));
	memset(m_DailyQuestGroupSize, 0, sizeof(m_DailyQuestGroupSize));	
}

CDailyQuestMgr::~CDailyQuestMgr()
{

}

BOOL CDailyQuestMgr::Init()
{
	memset(m_DailyQuestGroup, 0, sizeof(m_DailyQuestGroup));
	memset(m_DailyQuestGroupSize, 0, sizeof(m_DailyQuestGroupSize));

	return TRUE;
}

BOOL CDailyQuestMgr::UnInit(void)
{
	return TRUE;
}

CDailyQuestMgr& CDailyQuestMgr::GetInstance(void)
{
	return ms_Instance;
}

INT32 CDailyQuestMgr::AddDailyQuest(QUEST_DATA* pQuest)
{
	INT32 nRetCode = 0;

	LOG_PROCESS_ERROR(pQuest);

	for (INT32 nIndex = 0; nIndex < MAX_DAILY_QUEST_GROUP_COUNT; nIndex++)
	{
		if ((pQuest->nMinLevelLimit <= nIndex*5) && (pQuest->nMaxLevelLimit >= ((nIndex+1)*5)-1))
		{
			nRetCode = _AddDailyQuest(nIndex, pQuest->nQuestID);
			LOG_PROCESS_ERROR(nRetCode);
		}
	}

	return TRUE;
Exit0:
	return FALSE;
}

INT32 CDailyQuestMgr::GetRandomQuestIndex(INT32 nIndex)
{
	INT32 nRetCode = 0;
	INT32 nRandom = 0;

	LOG_PROCESS_ERROR(GetQuestCount(nIndex)>0);
	

	nRandom = g_Random(GetQuestCount(nIndex));
	LOG_PROCESS_ERROR(nRandom < MAX_REWARD_QUEST_COUNT_PER_GROUP);

	LOG_PROCESS_ERROR(GetQuestIDByIndex(nIndex,nRandom) != INVALID_QUEST_ID);

	return nRandom;
Exit0:
	return -1;
}

// Keep the original 0..19 save keys and first 64 slots byte compatible.
// A later page uses the high bits of the same INT32 key, never a wider shift.
namespace {
constexpr int stride = 32;
constexpr int width = MAX_REWARD_QUEST_COUNT_PER_GROUP;
static_assert(MAX_DAILY_QUEST_GROUP_COUNT <= stride && width == 64);
}
INT32 CDailyQuestMgr::SelectPage(INT32 bracket) const
{
    if (bracket < 0 || bracket >= MAX_DAILY_QUEST_GROUP_COUNT) return 0;
    const int count = m_DailyQuestGroupSize[bracket];
    if (count <= width) return bracket;
    return bracket + stride * (g_Random(count) / width);
}

INT32 CDailyQuestMgr::GetQuestIDByIndex(INT32 key, INT32 slot)
{
    if (slot < 0 || slot >= GetQuestCount(key)) return INVALID_QUEST_ID;
    return m_DailyQuestGroup[key % stride][key / stride * width + slot];
}

INT32 CDailyQuestMgr::GetQuestCount(INT32 key) const
{
    if (key < 0 || key % stride >= MAX_DAILY_QUEST_GROUP_COUNT ||
        key / stride > (MAX_REWARD_QUEST_COUNT - 1) / width) return 0;
    const int left = m_DailyQuestGroupSize[key % stride] - key / stride * width;
    return left < 0 ? 0 : (left > width ? width : left);
}

INT32 CDailyQuestMgr::GetIndexByQuestID(INT32 nLevelIndex, INT32 nQuestID)
{
	const INT32 count = GetQuestCount(nLevelIndex);
	for (INT32 nIndex = 0; nIndex < count; nIndex++)
	{
		if (GetQuestIDByIndex(nLevelIndex, nIndex) == nQuestID)
		{
			return nIndex;
		}
	}

	return -1;
}

BOOL CDailyQuestMgr::_AddDailyQuest(INT32 nIndex, INT32 nQuestID)
{
	INT32 nRetCode = 0;
	INT32 nQuestCount = 0;

	LOG_PROCESS_ERROR(nIndex >= 0 && nIndex < MAX_DAILY_QUEST_GROUP_COUNT);

	nQuestCount = m_DailyQuestGroupSize[nIndex];
	LOG_PROCESS_ERROR(nQuestCount < MAX_REWARD_QUEST_COUNT);

	m_DailyQuestGroup[nIndex][nQuestCount] = nQuestID;
	m_DailyQuestGroupSize[nIndex]++;

	return TRUE;
Exit0:
	CRI("error daily quest id : %d, level : %d-%d", nQuestID, nIndex * 5, (nIndex + 1) * 5 - 1);

	return FALSE;
}
