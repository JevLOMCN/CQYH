#pragma once

#include <string_view>

namespace cqyh::achievement {

// Keep the original condition enumeration and its indexed data ABI unchanged.
enum GreenCondition {
    RuneCarve = 1000,
    FriendIntimacyCount,
    EquipDress,
    WrestleRank,
    DragonSoulEnable,
    DragonSoulActiveRune,
    WushuangSkillLearnt,
    WushuangSkillUpgrade,
    BrotherFriendship
};

constexpr int GreenConditionId(std::string_view name)
{
    if (name == "adRuneCarve") return RuneCarve;
    if (name == "adFriendIntimacyCount") return FriendIntimacyCount;
    if (name == "adEquipDress") return EquipDress;
    if (name == "adWrestleRank") return WrestleRank;
    if (name == "adDragonSoulEnable") return DragonSoulEnable;
    if (name == "adDragonSoulActiveRune") return DragonSoulActiveRune;
    if (name == "adWushuangSkillLearnt") return WushuangSkillLearnt;
    if (name == "adWushuangSkillUpgrade") return WushuangSkillUpgrade;
    if (name == "adBrotherFriendship") return BrotherFriendship;
    return 0;
}

constexpr bool IsGreenCondition(int condition)
{
    return condition >= RuneCarve && condition <= BrotherFriendship;
}

enum GreenStatistic {
    WeaponUpLevelPoint = 1000,
    RewardWeeklyQuestCompleteCount,
    SoulBindCount,
    EnterSceneMoKu,
    EnterSceneTuMo,
    EnterSceneSpiderGallery,
    EnterSceneDemonTower,
    EnterSceneMagicTower,
    EnterSceneWarField,
    EnterSceneTreasury,
    EnterSceneWarriorTrial,
    HolyAttackMaximum,
    ArmorLevelupPoint,
    OpenTombCount,
    LifeGetExAward1,
    LifeGetExAward2,
    LegendPowerLevel,
    EnterFantasyMonster,
    ArmorAccessoryLevelupPoint,
    EnterSceneMoLongDungeon,
    PerfectMoLongDungeonLv1,
    PerfectMoLongDungeonLv2,
    WingsLevelup,
    PerfectMoLongDungeonLv3,
    ArmorJewelryLevelupPoint
};

constexpr int GreenStatisticId(std::string_view name)
{
    constexpr std::string_view names[] = {
        "avdWeaponUpLevelPoint", "avdRewardWeeklyQuestCompleteCount", "avdSoulBindCount",
        "avdEnterSceneMoKu", "avdEnterSceneTuMo", "avdEnterSceneSpiderGallery",
        "avdEnterSceneDemonTower", "avdEnterSceneMagicTower", "avdEnterSceneWarField",
        "avdEnterSceneTreasury", "avdEnterSceneWarriorTrial", "avdHolyAttackCount",
        "avdArmorLevelupPoint", "avdOpenTombCount", "avdLifeGetExAward1", "avdLifeGetExAward2",
        "avdLegendPowerLevel", "avdEnterFantasyMonster", "avdArmorAccessoryLevelupPoint",
        "avdEnterSceneMoLongDungeon", "avdPerfectMoLongDungeonLv1", "avdPerfectMoLongDungeonLv2",
        "avdWingsLevelup", "avdPerfectMoLongDungeonLv3", "avdArmorJewelryLevelupPoint"
    };
    for (int i = 0; i < int(sizeof(names) / sizeof(names[0])); ++i)
        if (names[i] == name) return WeaponUpLevelPoint + i;
    return 0;
}

constexpr bool IsGreenStatistic(int statistic)
{
    return statistic >= WeaponUpLevelPoint && statistic <= ArmorJewelryLevelupPoint;
}

// Persisted achievement-stat slots from the SystemV12 client enum. These
// follow the original server's last statistic (exercise time, slot 88).
constexpr int GreenCounterIndex(int statistic)
{
    switch (statistic)
    {
    case RewardWeeklyQuestCompleteCount: return 91;
    case EnterSceneMoKu: return 92;
    case EnterSceneTuMo: return 93;
    case EnterSceneDemonTower: return 94;
    case EnterSceneMagicTower: return 95;
    case EnterSceneSpiderGallery: return 96;
    case EnterSceneWarField: return 97;
    case EnterSceneTreasury: return 98;
    case EnterFantasyMonster: return 108;
    case EnterSceneMoLongDungeon: return 109;
    default: return -1;
    }
}

constexpr int GreenActivityCounterIndex(int sceneTemplate)
{
    switch (sceneTemplate)
    {
    case 72: return GreenCounterIndex(EnterSceneMoKu);
    case 80: return GreenCounterIndex(EnterSceneTuMo);
    case 227: return GreenCounterIndex(EnterSceneDemonTower);
    case 76: return GreenCounterIndex(EnterSceneMagicTower);
    case 73: return GreenCounterIndex(EnterSceneSpiderGallery);
    case 150: case 183: return GreenCounterIndex(EnterSceneWarField);
    case 151: case 184: return GreenCounterIndex(EnterSceneTreasury);
    case 107: return GreenCounterIndex(EnterFantasyMonster);
    case 36: return GreenCounterIndex(EnterSceneMoLongDungeon);
    default: return -1;
    }
}

enum GreenRoleVariable {
    BossKills = 1113,
    WeaponRuneRefinements = 1114,
    TalentInjections = 1115,
    ExcellentAttributeRefinements = 1116,
    WeaponUpgradeSuccesses = 1117,
    HighestWeaponUpgrade = 1118,
    DragonReshapes = 1119,
    HolyStonesUsed = 1121,
    BlessingOilsUsed = 1122,
    HighestWeaponLuck = 1123,
    DailyRewardQuests = 1124
};

template <class Role>
void RecordCount(Role* role, GreenRoleVariable variable)
{
    const auto current = role->GetVariable(variable);
    if (current >= 0 && current < 2147483647)
        role->SetVariable(variable, current + 1);
}

template <class Role>
void RecordHighest(Role* role, GreenRoleVariable variable, int value)
{
    if (value > role->GetVariable(variable))
        role->SetVariable(variable, value);
}

}
