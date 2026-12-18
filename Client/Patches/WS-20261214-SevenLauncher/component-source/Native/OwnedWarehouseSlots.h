#pragma once
#include <algorithm>
#include "SceneBoundaryProvider.h"
#include "Attribute14BoundaryProvider.h"

namespace owned_warehouse {
using owned_canonical_roles::Array;
using owned_canonical_roles::Memory;
using owned_scene_provider::Read;

inline constexpr int Bag = 1;
inline constexpr int Bank = 2;
inline constexpr std::size_t GameData = 0x3089c00;
inline constexpr std::size_t Capacities = 0xadc;
inline constexpr std::size_t SwapEntry = 0xce3530;
inline constexpr std::size_t DeleteEntry = 0xce79d0;
inline constexpr std::array<unsigned char, 16> SwapSignature{
    0x48,0x8b,0xc4,0x55,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x8d,0x68,0xa8};
inline constexpr std::array<unsigned char, 16> DeleteSignature{
    0x48,0x8b,0xc4,0x55,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x8d,0x68,0xa1};

using Allocator = void*(__fastcall*)(void*, unsigned, unsigned);

inline bool IsBagOrBank(unsigned container) {
    return container == Bag || container == Bank;
}

inline Array* Slots(void* manager, unsigned container) {
    if (!manager || !IsBagOrBank(container)) return nullptr;
    const auto offset = container == Bag ? 0xf4 : 0x124;
    auto* array = reinterpret_cast<Array*>(static_cast<unsigned char*>(manager) + offset);
    return Memory(array, sizeof(*array), true) ? array : nullptr;
}

inline bool ValidSlots(const Array& array) {
    return array.count >= 0 && array.capacity >= array.count && array.capacity <= 1024 &&
        (array.data ? array.capacity > 0 && Memory(array.data, sizeof(void*) * array.capacity, true)
                    : array.capacity == 0);
}

inline bool EnsureSlots(Array& array, unsigned count, Allocator allocate) {
    if (count > 255 || !ValidSlots(array)) return false;
    if (count <= static_cast<unsigned>(array.count)) return true;
    if (count > static_cast<unsigned>(array.capacity)) {
        if (!allocate) return false;
        auto* data = allocate(array.data, count * sizeof(void*), alignof(void*));
        if (!data) return false;
        array.data = data;
        array.capacity = static_cast<int>(count);
    }
    auto** entries = static_cast<void**>(array.data);
    std::fill(entries + array.count, entries + count, nullptr);
    array.count = static_cast<int>(count);
    return true;
}

inline Allocator GetAllocator(unsigned char* image) {
    using namespace owned_attribute14_provider;
    if (!ExecutableSignature(image, 0x82190, kRealloc)) return nullptr;
    return reinterpret_cast<Allocator>(image + 0x82190);
}

inline bool NativeMatches(unsigned char* image, unsigned op) {
    using owned_attribute14_provider::ExecutableSignature;
    return op == 130 ? ExecutableSignature(image, SwapEntry, SwapSignature)
                     : ExecutableSignature(image, DeleteEntry, DeleteSignature);
}

inline void* Manager(unsigned char* image) {
    auto* controller = Read<void*>(image, GameData + 0x81c);
    auto* pawn = Read<void*>(controller, 0x248);
    return Read<void*>(pawn, 0x99c);
}

inline bool Prepare(unsigned char* image, void* manager, unsigned container, unsigned count) {
    auto* array = Slots(manager, container);
    return array && EnsureSlots(*array, count, GetAllocator(image));
}

inline bool PrepareSwap(unsigned char* image, const unsigned char* bytes) {
    if (!IsBagOrBank(bytes[2]) || !IsBagOrBank(bytes[4])) return true;
    if (!Memory(image + GameData + Capacities, 9)) return false;
    const auto* limits = image + GameData + Capacities;
    if (bytes[3] >= limits[bytes[2]] || bytes[5] >= limits[bytes[4]]) return false;
    auto* manager = Manager(image);
    return Prepare(image, manager, bytes[2], limits[bytes[2]]) &&
           Prepare(image, manager, bytes[4], limits[bytes[4]]);
}

inline void ClearBankSlot(unsigned char* image, unsigned slot) {
    auto* array = Slots(Manager(image), Bank);
    if (array && ValidSlots(*array) && slot < static_cast<unsigned>(array->count))
        static_cast<void**>(array->data)[slot] = nullptr;
}
}
