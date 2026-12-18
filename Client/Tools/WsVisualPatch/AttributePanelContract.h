#pragma once
#include <cstddef>
#include <cstdint>
namespace ws::attribute_panel {
// Actual Shipping 148c90... only. This is a read-only layout contract; it does
// not write process memory or install hooks. Engine FString is 16 bytes here.
inline constexpr std::uintptr_t GetValueRva=0xdd9d50;
inline constexpr std::uintptr_t InitRva=0xdde9e0;
inline constexpr std::uintptr_t RangeInitRva=0xdd9100;
inline constexpr std::uintptr_t SkipClass6BranchRva=0xdd9304;
inline constexpr std::uint8_t SkipClass6Branch[]={0x0f,0x84,0x9f,0x01,0x00,0x00};
struct FStringLayout { wchar_t* data; std::int32_t count,capacity; };
static_assert(sizeof(FStringLayout)==16);
using GetValueFn=FStringLayout*(__fastcall*)(void* manager,FStringLayout* result,int group,int index);
using ListenerClassFn=int(__fastcall*)(void* listener);
using ListenerAttributeFn=int(__fastcall*)(void* listener,int attributeId);
inline constexpr std::size_t GroupsData=0x0c,GroupsCount=0x14,Listener=0x2c;
inline constexpr std::size_t GroupStride=0x20,ItemsData=0x10,ItemsCount=0x18,ItemStride=0x1dc;
inline constexpr std::size_t ValueIds=0x100,ValueIdsB=0x120,DifferValueType=0x1c4,ValueShowType=0x1d4;
inline constexpr std::size_t ListenerClassVslot=0x20,ListenerAttributeVslot=0x08;
// Runtime diagnosis must bounds-check group/index/class and capture original
// formatted result + schemaIDs + actual listener value. Do not change classId.
}
