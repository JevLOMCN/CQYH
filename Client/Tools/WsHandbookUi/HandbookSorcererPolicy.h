#pragma once
#include <string_view>
#include <optional>
#include <cstdint>
namespace ws_handbook {
// Local-only dataMap namespace. Do not send this value over the game protocol.
constexpr std::int32_t SorcererRuneType=1024;
inline std::optional<std::int32_t> ResolveSorcererRune(std::wstring_view enumName,std::wstring_view token) {
 if(enumName!=L"EHANDBOOK_TYPE")return std::nullopt;
 if(token==L"ht_Rune_Sorcerer"||token==L"htRune_Sorcerer"||token==L"E_ht_Rune_Sorcerer")return SorcererRuneType;
 return std::nullopt;
}
struct FStringView {const wchar_t* data;std::int32_t length;std::int32_t capacity;};
inline std::optional<std::wstring_view> BoundedToken(const FStringView& s) {
 if(!s.data||s.length<=0||s.length>128||s.capacity<s.length)return std::nullopt;
 if(s.data[s.length-1]!=0)return std::nullopt;
 return std::wstring_view(s.data,static_cast<std::size_t>(s.length-1));
}
// Call only after the sidecar verifies the complete array memory readable.
inline bool ValidRuneTypes(const std::int32_t* values,std::int32_t count,std::int32_t capacity) {
 if(!values||count!=7||capacity<count||capacity>128)return false;
 constexpr std::int32_t expected[7]={16,17,18,19,20,24,SorcererRuneType};
 for(int i=0;i<7;++i)if(values[i]!=expected[i])return false;
 return true;
}
inline bool ReadyToReveal(const std::int32_t* values,std::int32_t count,std::int32_t capacity,std::int32_t realRows) {
 return realRows==48&&ValidRuneTypes(values,count,capacity);
}
using HandbookManagerGetterFn=void*(*)(); // RVA C9FC40, initialization-aware singleton getter.
using HandbookCountFn=std::int32_t(*)(void*,std::uint32_t,std::uint32_t); // RVA C9D800.
constexpr std::uintptr_t ManagerInitializationFlagRva=0x308EAA8;
constexpr std::uintptr_t ManagerObjectRva=0x308E410;
constexpr std::uintptr_t FacadeRuneTypesRvaOffset=0x694;
// Shipping11119BE0: int __fastcall(void*Facade,const FString*,const wchar_t*enumName,int defaultValue).
// The installing sidecar must retain original lookup for every other token.
using EnumLookupFn=std::int32_t(*)(void*,const FStringView*,const wchar_t*,std::int32_t);
}
