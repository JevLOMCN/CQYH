#pragma once

#include "OwnedCanonicalRoleBridge.h"
#include <iterator>

namespace owned_character_panel {

constexpr wchar_t PackageName[] = L"UI_CharactorWidget";
constexpr auto QueueRva = 0x8c0b0;
constexpr auto CacheRva = 0x25cf350;
constexpr auto FreeRva = 0x821e0;
constexpr auto WorldStateRva = 0x326c980;
constexpr UINT WarmupDelayMs = 1500;

struct EngineString {
    const wchar_t* data;
    int count;
    int capacity;
};
static_assert(sizeof(EngineString) == 16 && offsetof(EngineString, count) == 8);

using Completion = void(__fastcall*)(void*, void*);
using QueuePackage = void(__fastcall*)(const EngineString*, Completion, void*, const void*, void*);
using FindPackageFile = int(__fastcall*)(void*, const wchar_t*, const void*, EngineString*, const void*);
using ReleaseAllocation = void(__fastcall*)(const void*);

using OwnScene = bool(*)(DWORD, std::uint32_t, std::uint64_t, std::uint32_t);

struct Pending {
    unsigned char* image = nullptr;
    UINT_PTR timer = 0;
    DWORD thread = 0;
    std::uint32_t role = 0;
    std::uint64_t epoch = 0;
    std::uint32_t map = 0;
    OwnScene scene = nullptr;
    FILE* log = nullptr;
};

inline Pending pending;
inline bool queued = false;
inline DWORD queueThread = 0;
inline ULONGLONG queuedAt = 0;

inline bool Enabled()
{
    wchar_t value[2]{};
    return GetEnvironmentVariableW(L"CQYH_SWVEN_CANONICAL_SCENE_ADAPTER", value, 2) == 1 && value[0] == L'1';
}

inline bool Matches(unsigned char* image)
{
    if (!image || image != reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr))) return false;
    static constexpr unsigned char queueBytes[] = {0x48,0x8b,0xc4,0x55,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x8b,0xec,0x48,0x83,0xec,0x60};
    static constexpr unsigned char resolverBytes[] = {0x48,0x8b,0x0d,0x69,0x21,0x54,0x02,0x48,0x8b,0x01,0x4c,0x89,0x74,0x24,0x20,0x4c,0x8d,0x4c,0x24,0x38,0xff,0x50,0x10};
    static constexpr unsigned char callbackBytes[] = {0x48,0x8b,0x47,0x38,0x48,0x8b,0x4f,0x30,0x48,0x8b,0x54,0x06,0x08,0x48,0x8b,0x49,0x60,0xff,0x14,0x06};
    static constexpr unsigned char freeBytes[] = {0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x48,0x8b,0x0d,0x80,0xc1,0x51,0x02};
    const auto equal = [image](unsigned rva, auto& expected) {
        return owned_canonical_roles::Memory(image + rva, sizeof(expected)) &&
               std::memcmp(image + rva, expected, sizeof(expected)) == 0;
    };
    return equal(QueueRva, queueBytes) && equal(0x8d1e0, resolverBytes) &&
           equal(0x8b740, callbackBytes) && equal(FreeRva, freeBytes) &&
           owned_role_bridge::ModuleIdentity(image,
               "084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e",
               "c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5");
}

inline bool InWorld(unsigned char* image)
{
    return owned_canonical_roles::Memory(image + WorldStateRva, sizeof(unsigned)) &&
           *reinterpret_cast<const unsigned*>(image + WorldStateRva) == 4;
}

inline bool ResolvePackage(unsigned char* image)
{
    const auto cacheSlot = reinterpret_cast<void**>(image + CacheRva);
    if (!owned_canonical_roles::Memory(cacheSlot, sizeof(*cacheSlot))) return false;
    const auto cache = *cacheSlot;
    if (!owned_canonical_roles::Memory(cache, sizeof(void*))) return false;
    const auto table = *reinterpret_cast<void***>(cache);
    if (!owned_canonical_roles::Memory(table, 3 * sizeof(*table))) return false;
    const auto slot = reinterpret_cast<std::uintptr_t>(table[2]);
    const auto base = reinterpret_cast<std::uintptr_t>(image);
    if (slot < base + 0x1000 || slot >= base + 0x1000 + 26407372) return false;

    EngineString resolved{};
    const int found = reinterpret_cast<FindPackageFile>(slot)(cache, PackageName, nullptr, &resolved, nullptr);
    const bool valid = found && resolved.data && resolved.count > 1 &&
                       resolved.count <= resolved.capacity && resolved.count <= 32768;
    if (resolved.data) reinterpret_cast<ReleaseAllocation>(image + FreeRva)(resolved.data);
    return valid;
}

inline void __fastcall Completed(void* package, void* context)
{
    if (!queued || GetCurrentThreadId() != queueThread || !context) return;
    auto* log = static_cast<FILE*>(context);
    fprintf(log, "F10 role panel package: completed=%d elapsed-ms=%llu\n", package != nullptr, GetTickCount64() - queuedAt);
    fflush(log);
}

inline void Cancel()
{
    if (!pending.timer || pending.thread != GetCurrentThreadId()) return;
    KillTimer(nullptr, pending.timer);
    pending = {};
}

inline void CALLBACK OnTimer(HWND, UINT, UINT_PTR timer, DWORD)
{
    if (timer != pending.timer || pending.thread != GetCurrentThreadId()) return;
    const auto request = pending;
    Cancel();
    if (queued || !Enabled() || !Matches(request.image) || !InWorld(request.image) ||
        !request.scene(request.thread, request.role, request.epoch, request.map)) return;

    const auto started = GetTickCount64();
    if (!ResolvePackage(request.image)) {
        fprintf(request.log, "F10 role panel package: skipped, native package cache lookup failed\n");
        fflush(request.log);
        return;
    }
    const auto lookupMs = GetTickCount64() - started;
    const EngineString name{PackageName, static_cast<int>(std::size(PackageName)), static_cast<int>(std::size(PackageName))};
    queueThread = request.thread;
    queuedAt = GetTickCount64();
    queued = true;
    reinterpret_cast<QueuePackage>(request.image + QueueRva)(&name, Completed, request.log, nullptr, nullptr);
    fprintf(request.log, "F10 role panel package: queued lookup-ms=%llu enqueue-ms=%llu\n", lookupMs, GetTickCount64() - queuedAt);
    fflush(request.log);
}

inline void Schedule(unsigned char* image, DWORD thread, std::uint32_t role, std::uint64_t epoch,
                     std::uint32_t map, OwnScene scene, FILE* log)
{
    if (queued || !Enabled() || !thread || thread != GetCurrentThreadId() || !role || !epoch || !map || !scene || !log || !Matches(image)) return;
    if (pending.timer && pending.thread != thread) return;
    if (pending.timer && pending.role == role && pending.epoch == epoch && pending.map == map) return;
    Cancel();
    const auto timer = SetTimer(nullptr, 0, WarmupDelayMs, OnTimer);
    if (timer) pending = {image, timer, thread, role, epoch, map, scene, log};
}

}
