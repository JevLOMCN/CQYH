#pragma once
#include <cstdint>
#include <cstddef>
namespace ws::visual {
enum class ManualPendingKind { Reserved, Automatic, PracticeDesire, Mounted };
enum class ManualPendingDecision { Wait, Replay, StartRiding, CancelIdentity, CancelTimeout };
struct ManualPendingIdentity {
    std::uint32_t role;
    std::uintptr_t controller, pawn;
    std::uint64_t epoch;
};
constexpr bool SameManualIdentity(ManualPendingIdentity a,ManualPendingIdentity b) {
    return a.role&&a.role==b.role&&a.controller==b.controller&&a.pawn==b.pawn&&a.epoch==b.epoch;
}
struct ManualPendingReadiness {
    bool valid, inGame, mounted, idle;
    ManualPendingIdentity identity;
};
struct ManualPendingProgress {
    ManualPendingKind kind;
    ManualPendingIdentity identity;
    std::uint64_t acceptedAt;
    bool ridingSent;
};
// Ten seconds bounds a Riding attempt. Automatic input gets a thirty-second
// hard lifetime and can replay only while the native action/queue is idle.
constexpr ManualPendingDecision AdvanceManualPending(ManualPendingProgress p,
    ManualPendingReadiness s,std::uint64_t now) {
    if(!s.valid||!s.inGame||!SameManualIdentity(p.identity,s.identity))
        return ManualPendingDecision::CancelIdentity;
    const auto elapsed=now>=p.acceptedAt?now-p.acceptedAt:30001;
    if(p.kind==ManualPendingKind::Mounted) {
        if(elapsed>=10000)return ManualPendingDecision::CancelTimeout;
        if(!s.idle)return ManualPendingDecision::Wait;
        if(!s.mounted)return ManualPendingDecision::Replay;
        return p.ridingSent?ManualPendingDecision::Wait:ManualPendingDecision::StartRiding;
    }
    if(elapsed>=30000)return ManualPendingDecision::CancelTimeout;
    if(p.kind==ManualPendingKind::Reserved)return ManualPendingDecision::Wait;
    return !s.mounted&&s.idle?ManualPendingDecision::Replay:ManualPendingDecision::Wait;
}
}
