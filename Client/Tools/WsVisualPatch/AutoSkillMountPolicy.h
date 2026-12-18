#pragma once
#include <cstdint>
#include "../../../Server/Common/define/mount_cast_policy.h"
namespace ws::visual {
enum class AutoSkillSource { Manual, Buff, Practice, DelayedPracticeClear, Unknown };
struct AutoSkillGuardState {
    bool readable;
    bool mounted;
    int queuedActions;
    int cannotInterrupt;
    bool recoveryBusy{};
};
constexpr AutoSkillSource AutoSkillCaller(std::uintptr_t returnRva)
{
    return returnRva==0x11bbe95 ? AutoSkillSource::Buff
        : returnRva==0x11c739f ? AutoSkillSource::Practice
        : returnRva==0x11c7375 ? AutoSkillSource::DelayedPracticeClear
        : AutoSkillSource::Unknown;
}
constexpr bool SuppressAutomaticSkill(AutoSkillSource source,AutoSkillGuardState state)
{
    return (source==AutoSkillSource::Buff||source==AutoSkillSource::Practice
        ||source==AutoSkillSource::DelayedPracticeClear)
        &&(!state.readable||state.mounted||state.queuedActions!=0||state.cannotInterrupt!=0||state.recoveryBusy);
}
}
