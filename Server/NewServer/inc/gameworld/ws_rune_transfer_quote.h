#pragma once
class CRole;
namespace WsRuneTransferQuote {
inline constexpr int QuoteOnly=-190113;
inline constexpr int ConfirmBase=1901000000,CancelBase=1902000000,TokenCount=1000000;
inline bool IsOption(int option) { return (option>ConfirmBase&&option<ConfirmBase+TokenCount)||(option>CancelBase&&option<CancelBase+TokenCount); }
// Return errSuccess only after a completed transfer. Quote/cancel returns QuoteOnly.
int Select(CRole* role,int option);
}
