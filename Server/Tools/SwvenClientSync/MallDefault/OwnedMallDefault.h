#pragma once

#include <windows.h>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace owned_mall_default {

struct SelectionSite {
    std::size_t rva;
    std::size_t valueOffset;
    std::array<unsigned char, 17> signature;
};

// Both OnShow and the normal-store initializer set the Scaleform menu index
// and then set the catalogue filter through the same native APIs.
inline constexpr std::size_t pageRva = 0xfd9000;
inline constexpr std::size_t pageSize = 0x1000;
inline constexpr unsigned char allGoods = 0;
inline constexpr unsigned char stockDefault = 2;
inline constexpr std::array sites = {
    SelectionSite{0xfd924a, 4, {0xc7,0x44,0x24,0x48,0x02,0x00,0x00,0x00,0x48,0x8b,0x1f,0x45,0x33,0xc0,0x48,0x8b,0x15}},
    SelectionSite{0xfd92ac, 1, {0xba,0x02,0x00,0x00,0x00,0x48,0x8d,0x0d,0xa8,0x03,0x21,0x02,0xe8,0x73,0xff,0xd7,0xff}},
    SelectionSite{0xfd955e, 4, {0xc7,0x44,0x24,0x68,0x02,0x00,0x00,0x00,0x48,0x8b,0x1e,0x45,0x33,0xc0,0x48,0x8b,0x15}},
    SelectionSite{0xfd95c0, 1, {0xba,0x02,0x00,0x00,0x00,0x48,0x8d,0x0d,0x94,0x00,0x21,0x02,0xe8,0x5f,0xfc,0xd7,0xff}},
};

inline constexpr std::string_view stockCodeSha = "c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5";
inline constexpr std::string_view patchedCodeSha = "23b84fa8f107d647ad9fbdbab111a9a1f620e5acfe354081158f0edbf03cccbb";
inline std::atomic<bool> installed{false};

inline bool MatchesCodeHash(std::string_view actual, std::string_view expected) {
    return actual == expected || (installed.load() && expected == stockCodeSha && actual == patchedCodeSha);
}

inline bool MatchesStockPage(const unsigned char* page) {
    for (const auto& site : sites) {
        if (std::memcmp(page + site.rva - pageRva, site.signature.data(), site.signature.size()) != 0) {
            return false;
        }
    }
    return true;
}

inline void WriteSelection(volatile unsigned char* page, unsigned char selection) {
    for (const auto& site : sites) {
        page[site.rva - pageRva + site.valueOffset] = selection;
    }
}

inline bool PatchVerifiedPage(unsigned char* page) {
    DWORD protection = 0;
    if (!MatchesStockPage(page) || !VirtualProtect(page, pageSize, PAGE_EXECUTE_READWRITE, &protection)) {
        return false;
    }
    if (!MatchesStockPage(page)) {
        DWORD unused = 0;
        VirtualProtect(page, pageSize, protection, &unused);
        return false;
    }

    WriteSelection(page, allGoods);
    DWORD unused = 0;
    if (FlushInstructionCache(GetCurrentProcess(), page, pageSize) && VirtualProtect(page, pageSize, protection, &unused)) {
        return true;
    }

    WriteSelection(page, stockDefault);
    FlushInstructionCache(GetCurrentProcess(), page, pageSize);
    VirtualProtect(page, pageSize, protection, &unused);
    return false;
}

// The caller is the native login thread after authenticating and committing a
// real role list, with the original full Shipping image already checked.
inline void ApplyBeforeWorld(unsigned char* image, FILE* log) {
    if (installed.load()) {
        return;
    }
    auto* page = image + pageRva;
    MEMORY_BASIC_INFORMATION region{};
    if (!VirtualQuery(page, &region, sizeof(region)) || region.State != MEM_COMMIT ||
        region.Type != MEM_IMAGE || region.AllocationBase != image ||
        (region.Protect != PAGE_EXECUTE_READ && region.Protect != PAGE_EXECUTE_WRITECOPY &&
         region.Protect != PAGE_EXECUTE_READWRITE) ||
        reinterpret_cast<std::uintptr_t>(region.BaseAddress) + region.RegionSize <
            reinterpret_cast<std::uintptr_t>(page) + pageSize ||
        !PatchVerifiedPage(page)) {
        std::fprintf(log, "P mall default skipped: native UI signature or page protection did not match\n");
        std::fflush(log);
        return;
    }
    installed.store(true);
    std::fprintf(log, "P mall default applied: all goods (0) for both native open paths\n");
    std::fflush(log);
}

} // namespace owned_mall_default
