#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace cqyh::quests {
// Reserved after checking the existing role variable users. Persisted by the
// normal role-variable block; the legacy 256-byte repeat-quest save is intact.
inline constexpr int FirstWingQuest = 10000275;
struct ExtendedMilestone { int id, persisted, startMap, finishMap; };
inline constexpr std::array ExtendedMilestones{
    ExtendedMilestone{FirstWingQuest,1956,147,147},
    ExtendedMilestone{10000280,2035,147,147},
    ExtendedMilestone{10000281,2036,147,40},
    ExtendedMilestone{10000277,2037,109,109},
    ExtendedMilestone{10000276,1948,147,147}, // Scholar: one-time Legend Power introduction.
    ExtendedMilestone{10000282,2039,40,40},
    ExtendedMilestone{10000283,2040,40,40},
    ExtendedMilestone{10000284,2041,147,147},
    ExtendedMilestone{10000285,2042,147,147},
};
inline constexpr int ExtendedRepeatBase=10000000;
inline constexpr bool MinimumGuideProgress(int quest, int index)
{
    switch (quest) {
    case 1571: return index==664;
    case 1573: return index==1217;
    case 1574: return index==1218;
    case 1575: return index==1219;
    case 1577: return index==1079;
    case 10000282: return index==1156;
    case 10000283: return index==1157;
    case 10000284: return index==1158;
    case 10000285: return index==1159;
    default: return false;
    }
}
inline constexpr int GuideMap(int quest)
{
    switch (quest) {
    case 1572: case 1573: case 1574: case 1575: case 1576: case 1577:
    case 1569: case 1570: case 1571: case 2011: case 2012:
    case 10000100: case 10000101: case 10000102: return 147;
    default: return 0;
    }
}
inline constexpr const ExtendedMilestone* FindExtendedMilestone(int quest)
{
    for (const auto& milestone:ExtendedMilestones)
        if (milestone.id==quest)
            return &milestone;
    return nullptr;
}
inline constexpr int FirstWingCompletionVariable = 1956;
inline constexpr unsigned FirstWingClientRepeatIndex = 275;
inline constexpr std::size_t FirstWingFooterSize = 12;
inline constexpr std::uint32_t FirstWingFooterTag = 0x31305157; // "WQ01"

inline void WriteMilestoneFooter(char* target, unsigned quest, bool completed)
{
    const std::uint32_t values[] = {FirstWingFooterTag, quest, completed ? 1u : 0u};
    for (unsigned field = 0; field < 3; ++field)
        for (unsigned byte = 0; byte < 4; ++byte)
            target[field * 4 + byte] = static_cast<char>(values[field] >> (byte * 8));
}

inline bool ReadMilestoneFooter(const std::uint8_t* bytes, std::size_t size, unsigned& quest, unsigned& completed)
{
    if (!bytes || size != FirstWingFooterSize)
        return false;
    std::uint32_t values[3]{};
    for (unsigned field = 0; field < 3; ++field)
        for (unsigned byte = 0; byte < 4; ++byte)
            values[field] |= std::uint32_t(bytes[field * 4 + byte]) << (byte * 8);
    if (values[0] != FirstWingFooterTag || !FindExtendedMilestone(static_cast<int>(values[1])) || values[2] > 1)
        return false;
    quest = values[1];
    completed = values[2];
    return true;
}
inline void WriteFirstWingFooter(char* target, bool completed)
{
    WriteMilestoneFooter(target,FirstWingQuest,completed);
}
inline bool ReadFirstWingFooter(const std::uint8_t* bytes, std::size_t size, unsigned& completed)
{
    unsigned quest=0;
    return ReadMilestoneFooter(bytes,size,quest,completed) && quest==FirstWingQuest;
}
}
