#pragma once
#include "external_message_header.h"
namespace ExternalMessage {
// Dedicated native envelope. Existing client/native messages keep their layouts.
constexpr unsigned short ws_commerce_message=850;
#pragma pack(push,1)
struct WS_COMMERCE_MESSAGE : FLEX_MESSAGE_HEADER { unsigned short wClientMessage; char acData[0]; };
#pragma pack(pop)
}
namespace WsGmmContract {
// Stored in the existing Auction.open byte; ordinary auctions remain0/1.
constexpr unsigned char ChannelFlag=0x40;
constexpr unsigned char CurrentChannelFlag=0x41; // Current client quotes a per-unit price.
constexpr unsigned char PartialSaleChannelFlag=0x42; // Historical split record; delivery is a simple stack attachment.
constexpr unsigned char PartialReservedStatus=17;
constexpr unsigned char PartialItemDeliveredStatus=18;
constexpr unsigned char BuyTypeMask=0x3f;
constexpr int ListingGoldFee=10000;
constexpr unsigned char ItemDeliveredStatus=16;
constexpr int SaleTaxPer10000=500;
constexpr unsigned int Durations[]={43200,86400,172800};
inline bool IsChannel(unsigned char flags){return flags==ChannelFlag||flags==CurrentChannelFlag||flags==PartialSaleChannelFlag;}
}
