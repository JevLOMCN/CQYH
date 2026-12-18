#pragma once
#include <cstddef>
#include <cstdint>
namespace ws::hit_diag {
inline constexpr std::uintptr_t Handler97Rva=0xd575f0,PushEffectRva=0xbb2290,LookupRva=0xd24ba0;
inline constexpr std::uintptr_t FacadeGetterRva=0xba0240,ActorLookupRva=0x11060f0;
inline constexpr std::uint8_t HandlerProlog[]={0x48,0x89,0x54,0x24,0x10,0x55,0x56,0x57,0x41,0x54};
inline constexpr std::uint8_t LookupProlog[]={0x40,0x55,0x56,0x57,0x48,0x83,0xec,0x50,0x48};
inline constexpr std::uint8_t PushProlog[]={0x48,0x8b,0xc4,0x48,0x89,0x50,0x10,0x55,0x56,0x57};
struct EffectNode {
 std::uint32_t caster,target,baseActor,skill,level,rune,serial;
 std::int32_t castId,index;std::uint32_t flags;std::int32_t delta,parry;
 void* baseAbilityNode;
};
static_assert(sizeof(EffectNode)==56&&offsetof(EffectNode,flags)==0x24&&offsetof(EffectNode,delta)==0x28);
inline constexpr std::uint32_t CompoundKey(std::uint32_t id,std::uint32_t level,std::uint32_t rune){return (id<<16)|(level<<8)|rune;}
inline constexpr std::uint32_t BaseKey(std::uint32_t key){return (key&0xffff0000u)|(key&0xffu);}
// Actual callback consumes RCX=self/RDX=packet; its body does not read R8.
// Third argument is deliberately opaque: forward untouched, do not call it size.
// Return is unknown; preserve RAX via uintptr_t trampoline.
using HandlerFn=std::uintptr_t(__fastcall*)(void*,const void*,std::uintptr_t opaqueR8);
using LookupFn=void*(__fastcall*)(void*,std::uint32_t key);
using GetterFn=void*(__fastcall*)();
using ActorLookupFn=void*(__fastcall*)(void*,std::uint32_t objectId);
using PushFn=void(__fastcall*)(void*,EffectNode*);
inline constexpr std::uintptr_t BaseManagerGetterRva=0xd20920,BaseLookupRva=0xd1d1f0;
inline constexpr std::size_t TargetHitStatsComponent=0x568,HitStatsDispatchVslot=0x18;
inline constexpr std::uintptr_t NormalHitStatsCallRva=0xbb2e10;
// Bounded TLS97 context; <=12 entries, no raw packet dump. Record only IDs,
// level/rune/serial/cast/trap/extra/flags/delta, lookup key/base/result and target
// existence. PushEffect can be delayed, so associate by EffectNode exact fields;
// don't require TLS97 for delayed PushEffect, but still enforce the same budget.
// Never re-run loader for diagnosis or invoke +568 dispatch manually. Merely
// reading its vtable pointer does not prove dispatch occurred. Actor class
// getter is IIMMOActor (dtor, GetUObjectInterface, GetActorType): actual
// BB4558 supplies actor+578, calls virtual+10 and uses AL; old generated
// interface declaration corroborates. Validate function pointer image range.
inline constexpr std::size_t ActorTypeInterface=0x578,ActorTypeVslot=0x10;
using ActorTypeFn=std::uint8_t(__fastcall*)(const void* actorInterface);
}

