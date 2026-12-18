#include "stdafx.h"
#include "real_money_shop_data.h"
#include "read_data_helper.h"

BOOL REAL_MONEY_SHOP_DATA::ReadLine(INT32& rnID, const char*& rpcszName, REAL_MONEY_SHOP_DATA* pData, CTabFile* pTabConfig, INT32 nRow)
{
    INT32 fitClass = 127;
    READ_START();

    READ_INT("ItemID", m_nItemTemplateID);
    READ_INT("ItemCount", m_shItemCount);
    READ_INT("Page", m_byPage);
    READ_INT("Flag", m_byFlag);
    READ_INT("CurrentPrice", m_nCurrentPrice);
    READ_INT("OriginalPrice", m_nOriginalPrice);
    READ_INT("RenQi", m_nRenQi);
    // Older local catalogues omitted this column and permitted every class.
    for (INT32 column = 0; column < pTabConfig->GetColCount(); ++column)
    {
        if (std::string_view(pTabConfig->GetColName(column)) != "FitClass")
            continue;
        LOG_PROCESS_ERROR(pTabConfig->ReadData(column, nRow, fitClass) && fitClass > 0 && fitClass <= 127);
        break;
    }
    pData->m_byFitClass = static_cast<UINT8>(fitClass);

    READ_END(m_nItemTemplateID);
}
