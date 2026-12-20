#pragma once
#include <array>
#include <cstring>
#include <cstddef>

namespace cqyh::pickup {
// Per-character F12 settings, independent of pause/resume and battle lifetime.
// Both halves use AssistDrop group numbers, not item template IDs.
class LootFilter {
    unsigned groups_ = 0;
    std::array<unsigned char,384> bits_{};
    bool bit(unsigned n) const { return (bits_[n/8] & (1u << (n%8))) != 0; }
public:
    unsigned groups() const { return groups_; }
    bool apply(unsigned groups, const unsigned char* data, unsigned bytes) {
        if (!data || (groups!=1120 && groups!=1536) || bytes!=groups/4) return false;
        groups_=groups;
        std::memcpy(bits_.data(),data,bytes);
        return true;
    }
    bool allows(unsigned group, bool& valuable) const {
        if (group>=groups_ || !bit(group)) return false;
        valuable=valuable || bit(group+groups_);
        return true;
    }

    // Optional bytes after all indexed v3 blocks, inside the existing role CRC.
    // Old readers only visit BlockTable. Never displace mandatory role data.
    unsigned save(char* out, unsigned capacity) const {
        const unsigned size=8+groups_/4;
        if (!out || !groups_ || capacity<size) return 0;
        std::memcpy(out,groups_==1536 ? "WSLF1NEW" : "WSLF1OLD",8);
        std::memcpy(out+8,bits_.data(),size-8);
        return size;
    }
    bool restore(const char* tail, unsigned bytes) {
        groups_=0;
        if (!tail || bytes<8) return false;
        const unsigned groups=!std::memcmp(tail,"WSLF1NEW",8) ? 1536 :
            !std::memcmp(tail,"WSLF1OLD",8) ? 1120 : 0;
        return apply(groups,reinterpret_cast<const unsigned char*>(tail+8),bytes-8);
    }
};
}
