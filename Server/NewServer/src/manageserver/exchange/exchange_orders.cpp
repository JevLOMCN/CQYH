#include "stdafx.h"
#include "exchange_orders.h"
#include "exchange_mgr.h"
#include "exchange_history.h"
#include "db/ms_sql_stmt_list.h"
#include "real_money_shop/oa_bill_mgr.h"
#include "role_data_mgr.h"
#include "money_def.h"
#include "manageserver.h"
#include "ws_exchange_local.h"
#include <algorithm>

BOOL CExchangeOrders::Init()
{
    return TRUE;
}

BOOL CExchangeOrders::UnInit()
{
    m_sell_orders.clear();
    m_buy_orders.clear();

    return TRUE;
}

void CExchangeOrders::AddOrder(Order* order)
{
    LOG_PROCESS_ERROR(order);
    LOG_PROCESS_ERROR(order->m_byOrderType == eotBuy || order->m_byOrderType == eotSell);
    LOG_PROCESS_ERROR(order->m_byOrderStatus == eosEffective);

    if (order->m_byOrderType == eotBuy)
    {
        m_buy_orders[order->m_nPrice].AddOrder(order);
    }
    else
    {
        m_sell_orders[order->m_nPrice].AddOrder(order);
    }

Exit0:
    return;
}

BOOL CExchangeOrders::CancelOrder(Order* order)
{
    LOG_PROCESS_ERROR(order);
    LOG_PROCESS_ERROR(order->m_byOrderType == eotBuy || order->m_byOrderType == eotSell);

    if (order->m_byOrderType == eotBuy)
    {
        BUYING_ORDER_MAP::iterator it = m_buy_orders.find(order->m_nPrice);
        LOG_PROCESS_ERROR(it != m_buy_orders.end());

        {
            OrderList& order_list = it->second;
            order_list.m_nHandCount -= order->m_nCurCount;
            order_list.m_lstOrders.remove(order);
            if (order_list.m_lstOrders.empty())
            {
                LOG_CHECK_ERROR(order_list.m_nHandCount == 0);
                m_buy_orders.erase(it);
            }
        }
    }
    else
    {
        SELLING_ORDER_MAP::iterator it = m_sell_orders.find(order->m_nPrice);
        LOG_PROCESS_ERROR(it != m_sell_orders.end());

        {
            OrderList& order_list = it->second;
            order_list.m_nHandCount -= order->m_nCurCount;
            order_list.m_lstOrders.remove(order);
            if (order_list.m_lstOrders.empty())
            {
                LOG_CHECK_ERROR(order_list.m_nHandCount == 0);
                m_sell_orders.erase(it);
            }
        }
    }

    return TRUE;

Exit0:
    return FALSE;
}

void CExchangeOrders::GetBuyingPrices(UINT8 requirecount, UINT8& count, INT32 price[], INT32 handcount[]) const
{
    count = 0;
    for (BUYING_ORDER_MAP::const_iterator it = m_buy_orders.begin(); it != m_buy_orders.end(); ++it)
    {
        price[count] = it->first;
        handcount[count] = it->second.m_nHandCount;
        count++;

        if (count >= requirecount)
            break;
    }
}

void CExchangeOrders::GetSellingPrices(UINT8 requirecount, UINT8& count, INT32 price[], INT32 handcount[]) const
{
    count = 0;
    for (SELLING_ORDER_MAP::const_iterator it = m_sell_orders.begin(); it != m_sell_orders.end(); ++it)
    {
        price[count] = it->first;
        handcount[count] = it->second.m_nHandCount;
        count++;

        if (count >= requirecount)
            break;
    }
}

void CExchangeOrders::GetCounts(UINT8 ordertype, INT32 price, UINT8 requirecount, UINT8& count, UINT32 roleid[], INT32 handcount[], UINT64 orderid[]) const
{
    count = 0;
    if (ordertype == eotBuy)
    {
        BUYING_ORDER_MAP::const_iterator it = m_buy_orders.find(price);
        if (it != m_buy_orders.end())
        {
            const OrderList& ol = it->second;
            for (std::list<Order*>::const_iterator it2 = ol.m_lstOrders.begin(); it2 != ol.m_lstOrders.end(); ++it2)
            {
                roleid[count] = (*it2)->m_dwRoleID;
                handcount[count] = (*it2)->m_nCurCount;
                orderid[count] = (*it2)->m_qwOrderID;

                count++;
                if (count >= requirecount)
                    break;
            }
        }
    }
    else
    {
        SELLING_ORDER_MAP::const_iterator it = m_sell_orders.find(price);
        if (it != m_sell_orders.end())
        {
            const OrderList& ol = it->second;
            for (std::list<Order*>::const_iterator it2 = ol.m_lstOrders.begin(); it2 != ol.m_lstOrders.end(); ++it2)
            {
                roleid[count] = (*it2)->m_dwRoleID;
                handcount[count] = (*it2)->m_nCurCount;
                orderid[count] = (*it2)->m_qwOrderID;

                count++;
                if (count >= requirecount)
                    break;
            }
        }
    }
}

BOOL CExchangeOrders::MainLoop()
{
    BOOL bRet = FALSE;
    UINT32 curtime = CManageServer::GetInstance().GetGameTime();

    // Local CloseLocal may erase an entire price level. Never invoke it
    // while MainLoop/OrderList owns an iterator or reference into that book.
    if (m_bLocal)
    {
        std::vector<UINT64> expired;
        const auto collect = [&](const auto& book) {
            for (const auto& level : book)
                for (const auto* order : level.second.m_lstOrders)
                    if (order && order->m_dwRoleID && order->m_byOrderStatus == eosEffective &&
                        UINT64(order->m_dwOrderTime) + EXCHANGE_TIME < curtime)
                        expired.push_back(order->m_qwOrderID);
        };
        collect(m_buy_orders);
        collect(m_sell_orders);
        auto& manager = CExchangeMgr::GetInstance();
        for (const auto id : expired)
        {
            // Resolve by authoritative pool ID after each previous close; a
            // finished-history cap can release old pooled records.
            auto* order = manager.m_order_pool.Find(id);
            if (order && order->m_byOrderStatus == eosEffective &&
                WsExchange::Local(order->m_szBillingOrderID))
                manager.CloseLocal(order, eosExpired);
            if (!manager.LocalReady()) return FALSE;
        }
        Refresh();
        return MainLoopLocal();
    }

    //Process expired orders
    for (BUYING_ORDER_MAP::iterator it = m_buy_orders.begin(); it != m_buy_orders.end();)
    {
        OrderList& order_list = it->second;
        order_list.ClearExpireOrder();
        if (order_list.m_nHandCount <= 0)
        {
            m_buy_orders.erase(it++);
        }
        else
        {
            ++it;
        }
    }
    for (SELLING_ORDER_MAP::iterator it = m_sell_orders.begin(); it != m_sell_orders.end();)
    {
        OrderList& order_list = it->second;
        order_list.ClearExpireOrder();
        if (order_list.m_nHandCount <= 0)
        {
            m_sell_orders.erase(it++);
        }
        else
        {
            ++it;
        }
    }


    //Match orders
    while (!m_buy_orders.empty() && !m_sell_orders.empty() && m_buy_orders.begin()->first >= m_sell_orders.begin()->first)
    {
        OrderList& buy_list = m_buy_orders.begin()->second;
        OrderList& sell_list = m_sell_orders.begin()->second;
        INT32 final_price = m_sell_orders.begin()->first;
        LOG_PROCESS_ERROR(final_price > 0);

        while(!buy_list.m_lstOrders.empty() && !sell_list.m_lstOrders.empty())
        {
            Order* buy_order = buy_list.m_lstOrders.front();
            Order* sell_order = sell_list.m_lstOrders.front();

            INT32 tax = (final_price * EXCHANGE_TAX + 99) / 100;
            if (tax < 1)
                tax = 1;
            
            INT32 final_count = buy_order->m_nCurCount;
            if (final_count > sell_order->m_nCurCount)
                final_count = sell_order->m_nCurCount;
            LOG_PROCESS_ERROR(final_count > 0);

            INT32 final_tax = tax * final_count;
            INT32 final_money = final_price * final_count;

            if (sell_order->m_dwRoleID)
            {
                MS_ROLE_DATA* buyer = CRoleDataMgr::GetInstance().FindRole(buy_order->m_dwRoleID);
                LOG_PROCESS_ERROR(buyer);
                
                MS_ROLE_DATA* seller = CRoleDataMgr::GetInstance().FindRole(sell_order->m_dwRoleID);
                LOG_PROCESS_ERROR(seller);

                bRet = COABillMgr::GetInstance().DoTransferCurrency(buy_order->m_qwOrderID, sell_order->m_qwOrderID, buyer, seller,
                    buy_order->m_szBillingOrderID, final_count, final_money, final_tax);
                LOG_PROCESS_ERROR(bRet);
            }
            else
            {
                bRet = COABillMgr::GetInstance().DoConfirmFrozenCurrency(buy_order->m_qwOrderID, sell_order->m_qwOrderID, buy_order->m_dwRoleID, buy_order->m_szBillingOrderID, final_count, final_money);
                LOG_PROCESS_ERROR(bRet);
            }

            bRet = CExchangeHistory::GetInstance().AddPrice(m_byGroupID, final_price, final_count, curtime);
            LOG_PROCESS_ERROR(bRet);

            buy_list.m_nHandCount -= final_count;
            buy_order->m_nCurCount -= final_count;
            buy_order->m_nCurMoney -= final_money;

            bRet = CManageServer::GetInstance().GetSqlMgr().AsyncExecSqlStmt(msqlUpdateExchangeOrderCount, NULL, NULL, "ddul", buy_order->m_nCurCount, buy_order->m_nCurMoney, buy_order->m_qwOrderID);
            LOG_CHECK_ERROR(bRet);

            if (buy_order->m_nCurCount == 0)
            {
                buy_list.m_lstOrders.pop_front();
                CExchangeMgr::GetInstance().m_role_buying_order_list[buy_order->m_dwRoleID].remove(buy_order);
            }

            sell_list.m_nHandCount -= final_count;
            sell_order->m_nCurCount -= final_count;
            sell_order->m_nCurMoney -= final_count * 10000;
            
            bRet = CManageServer::GetInstance().GetSqlMgr().AsyncExecSqlStmt(msqlUpdateExchangeOrderCount, NULL, NULL, "ddul", sell_order->m_nCurCount, sell_order->m_nCurMoney, sell_order->m_qwOrderID);
            LOG_CHECK_ERROR(bRet); 
            
            if (sell_order->m_nCurCount == 0)
            {
                sell_list.m_lstOrders.pop_front();
                CExchangeMgr::GetInstance().m_role_selling_order_list[sell_order->m_dwRoleID].remove(sell_order);

                CExchangeMgr::GetInstance()._DeleteOrder(sell_order, eosFinished);
            }

            bRet = CManageServer::GetInstance().GetSqlMgr().AsyncExecSqlStmt(msqlInsertExchangeLog, NULL, NULL, "ucududuluduldd", m_byGroupID,
                curtime, sell_order->m_dwRoleID, sell_order->m_qwOrderID, buy_order->m_dwRoleID, buy_order->m_qwOrderID, final_price, final_count);
            CExchangeMgr::GetInstance().AddLog(sell_order->m_dwRoleID, sell_order->m_qwOrderID, curtime, eotSell, final_price, final_count);
            CExchangeMgr::GetInstance().AddLog(buy_order->m_dwRoleID, buy_order->m_qwOrderID, curtime, eotBuy, final_price, final_count);
        }

        if (buy_list.m_lstOrders.empty())
        {
            LOG_CHECK_ERROR(buy_list.m_nHandCount == 0);
            m_buy_orders.erase(m_buy_orders.begin());
        }

        if (sell_list.m_lstOrders.empty())
        {
            LOG_CHECK_ERROR(sell_list.m_nHandCount == 0);
            m_sell_orders.erase(m_sell_orders.begin());
        }
    }

    return TRUE;

Exit0:
    return FALSE;
}

void OrderList::ClearExpireOrder()
{
    for (std::list<Order*>::iterator it = m_lstOrders.begin(); it != m_lstOrders.end();)
    {
        Order* order = *it;

        if (order->m_dwRoleID && order->m_dwOrderTime + EXCHANGE_TIME < CManageServer::GetInstance().GetGameTime())
        {
            if (WsExchange::Local(order->m_szBillingOrderID)) {
                ++it;
                // Local expiry is processed by the owning book snapshot above.
                // Closing here could delete this OrderList and its caller iterator.
                continue;
            }
            m_nHandCount -= order->m_nCurCount;
            m_lstOrders.erase(it++);

            if (order->m_byOrderType == eotBuy)
                CExchangeMgr::GetInstance().m_role_buying_order_list[order->m_dwRoleID].remove(order);
            else
                CExchangeMgr::GetInstance().m_role_selling_order_list[order->m_dwRoleID].remove(order);

            //TODO: send msg to client

            CExchangeMgr::GetInstance()._DeleteOrder(order, eosExpired);
        }
        else
        {
            ++it;
        }
    }
}

void CExchangeOrders::Refresh()
{
    const auto prune=[](auto& book) {
        for (auto level=book.begin();level!=book.end();) {
            auto& list=level->second;
            list.m_nHandCount=0;
            for (auto it=list.m_lstOrders.begin();it!=list.m_lstOrders.end();) {
                auto* order=*it;
                if (order->m_byOrderStatus!=eosEffective || order->m_nCurCount<=0) it=list.m_lstOrders.erase(it);
                else {list.m_nHandCount+=order->m_nCurCount;++it;}
            }
            if (list.m_lstOrders.empty()) level=book.erase(level); else ++level;
        }
    };
    prune(m_buy_orders);prune(m_sell_orders);
}
BOOL CExchangeOrders::MainLoopLocal()
{
    // Price priority, then insertion order. Own characters/accounts cannot
    // manufacture turnover or block every other eligible pair at that price.
    Refresh();
    for (int budget=0;budget<64;++budget) {
        Order* buyer=nullptr;Order* seller=nullptr;
        for (auto& buys:m_buy_orders) {
            for (auto& sells:m_sell_orders) {
                if (buys.first<sells.first) break;
                for (auto* b:buys.second.m_lstOrders) {
                    auto* br=CRoleDataMgr::GetInstance().FindRole(b->m_dwRoleID);
                    if (!br) continue;
                    for (auto* a:sells.second.m_lstOrders) {
                        auto* sr=CRoleDataMgr::GetInstance().FindRole(a->m_dwRoleID);
                        if (sr && a->m_dwRoleID!=b->m_dwRoleID && strcmp(br->szUserName,sr->szUserName)!=0) {buyer=b;seller=a;break;}
                    }
                    if (buyer) break;
                }
                if (buyer) break;
            }
            if (buyer) break;
        }
        if (!buyer || !seller) break;
        const auto count=(std::min)(buyer->m_nCurCount,seller->m_nCurCount);
        // Maker price, not the newly submitted taker's limit; any surplus
        // remains escrowed until the buy order finishes or is cancelled.
        const auto price=buyer->m_dwOrderTime<seller->m_dwOrderTime ? buyer->m_nPrice : seller->m_nPrice;
        if (!CExchangeMgr::GetInstance().MatchLocal(m_byGroupID,buyer,seller,price,count)) return FALSE;
        Refresh();
    }
    return TRUE;
}
