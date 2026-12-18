#include "stdafx.h"
#include "level_data.h"
#include <charconv>
#include <cstring>
#include "script_mgr.h"
#include "id_def.h"


BOOL ROLE_LEVEL_DATA::ReadLine(INT32& rnID, const char*& rpcszName, ROLE_LEVEL_DATA* pData, CTabFile* pTabConfig, INT32 nRow)
{
    READ_START();

    READ_INT("Level", m_nLevel);
    // Windows strtol saturates at INT_MAX. Parse the unsigned decimal directly.
    {
        char raw[32]{};
        LOG_PROCESS_ERROR(pTabConfig->ReadData("MaxExp", nRow, raw, sizeof(raw)));
        const char* end=raw+std::strlen(raw);
        auto parsed=std::from_chars(raw,end,pData->m_nMaxExp);
        LOG_PROCESS_ERROR(parsed.ec==std::errc{} && parsed.ptr==end && pData->m_nMaxExp>0);
    }
    READ_INT("Pow", m_nPow);
    READ_INT("MoneyType01DailyUseLimit", m_nMoneyType01DailyUseLimit);
    READ_INT("MoneyType02DailyEarnLimit", m_nMoneyType02DailyEarnLimit);
    READ_INT("MoneyTypeBFTotalLimit", m_nMoneyTypeBFTotalLimit);
    READ_INT("MoneyTypeBFWeeklyEarnLimit", m_nMoneyTypeBFWeeklyEarnLimit);
    READ_INT("MoneyTypeArenaTotalLimit", m_nMoneyTypeArenaTotalLimit);
    READ_INT("MoneyTypeArenaWeeklyEarnLimit", m_nMoneyTypeArenaWeeklyEarnLimit);
    READ_INT("DailyExpLimit", m_nDailyExpLimit);
    READ_INT("MaxExtraExp", m_nMaxExtraExp);
	READ_INT("DailyExtraExp", m_nDailyExtraExp);
    READ_INT("GoldPoolPer5Min", m_nGoldPoolPer5Min);
    READ_INT("ExerciseExpPerHour", m_nExerciseExpPerHour);
	READ_INT("OnlineExtraExpPer5Min", m_nOnlineExtraExpPer5Min);

    READ_END(m_nLevel);
}

BOOL HERO_LEVEL_DATA::ReadLine(INT32& rnID, const char*& rpcszName, HERO_LEVEL_DATA* pData, CTabFile* pTabConfig, INT32 nRow)
{
    READ_START();

    READ_INT("Level", m_nLevel);
    READ_INT("MaxExp", m_nMaxExp);

    READ_END(m_nLevel);
}


INT64 GetMaxExp(INT32 nObjType, INT32 nLevel)
{
	if(nObjType == otHero)
	{
		const HERO_LEVEL_DATA* poLevel = CDataManager<HERO_LEVEL_DATA>::GetInstance().GetData(nLevel);
		LOG_PROCESS_ERROR(poLevel);

		return poLevel->m_nMaxExp;
	}
	else if(nObjType == otRole)
	{
		const ROLE_LEVEL_DATA* poLevel = CDataManager<ROLE_LEVEL_DATA>::GetInstance().GetData(nLevel);
		LOG_PROCESS_ERROR(poLevel);

		return poLevel->m_nMaxExp;
	}

Exit0:
	return -1;
}