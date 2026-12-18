#pragma once
#include "std_type.h"
#include <vector>
struct Auction;struct MS_ONLINE_ROLE_DATA;
namespace WsGmm {
bool Is(const Auction* order);
bool Reserved(UINT32 order);
bool RetryPaid(UINT32 order);
bool CompletePurchase(UINT32 role,UINT32 order,INT32 result,INT64 amount);
void List(MS_ONLINE_ROLE_DATA* player,unsigned char kind,int filter=0);
void History(MS_ONLINE_ROLE_DATA* player);
void Notify(UINT32 session,unsigned char action);
void NotifyOrder(UINT32 session,const Auction* order,unsigned char action);
void SuppressOrNotifyFinished(UINT32 session,UINT32 order);
}
