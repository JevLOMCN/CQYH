#pragma once

// The Green harvest import reserves these two ranges for its own groups.
// Profession groups reserve eight consecutive IDs: a table key followed by
// seven profession-specific weighted pools in native CHAR_CLASS_TYPE order.
namespace GreenDoodadDrop
{
constexpr int ProfessionBegin = 1350000000;
constexpr int UniversalBegin = 1360000000;
constexpr int End = 1370000000;
constexpr int ProfessionCount = 7;
constexpr int GroupStride = ProfessionCount + 1;

constexpr bool IsHarvestGroup(int group)
{
    return group >= ProfessionBegin && group < End;
}

constexpr int ForProfession(int group, int profession)
{
    if (group < ProfessionBegin || group >= UniversalBegin)
        return group;

    if ((group - ProfessionBegin) % GroupStride != 0 || profession < 0 || profession >= ProfessionCount)
        return 0;

    return group + profession + 1;
}
}
