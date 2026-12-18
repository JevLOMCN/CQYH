#pragma once
#include <cstdint>
namespace ws::visual {
struct AutoPriorityState {
    bool readable{},mainController{},mounted{},nested{},replaceFront{};
    int actionCount{},cannotInterrupt{},totalCommands{};
    bool nativeCanUse{};
};
constexpr bool EvaluateAutoBeforeManual(AutoPriorityState s){
    return s.readable&&s.mainController&&!s.mounted&&!s.nested&&s.replaceFront
        &&s.actionCount==0&&s.cannotInterrupt==0&&s.totalCommands==0&&s.nativeCanUse;
}
struct PracticePrioritySlot {std::uint16_t id{};bool enabled{};float remaining{};};
constexpr int DueNativePractice(PracticePrioritySlot first,PracticePrioritySlot second){
    // Actual11C7375..739A: slot1 wins when both are due. NaN is not due.
    return first.enabled&&first.id&&first.remaining<=0 ? first.id
        : second.enabled&&second.id&&second.remaining<=0 ? second.id : 0;
}
enum class AutoAdmission { None, QueueAdded, DesireOnly };
constexpr AutoAdmission ObserveAutoAdmission(int before,int after,bool desireOwned){
    return before<0||after<0 ? AutoAdmission::None
        : after>before ? AutoAdmission::QueueAdded
        : desireOwned ? AutoAdmission::DesireOnly : AutoAdmission::None;
}
}
