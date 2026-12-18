#pragma once
// All checks run on the trusted server template, before it is published.
// Never change the accepted character record or the actual number killed.
namespace ws_quest_kills {
struct Rule { int quest, npc[4], group[4], before[4], required[4]; };
inline constexpr Rule rules[] = {
#include "ws_quest_kill_compat.generated.inc"
};
template<class Q> inline bool Apply(Q& q) {
    for (const auto& r : rules) {
        if (r.quest > q.nQuestID) break;
        if (r.quest != q.nQuestID) continue;
        for (int i=0; i<4; ++i) {
            if (q.nCheckKillNpcID[i]!=r.npc[i] || q.nCheckKillNpcGroupID[i]!=r.group[i] ||
                q.nCheckKillNpcCnt[i]!=r.before[i] || r.required[i]>r.before[i] ||
                (r.before[i]>0 && r.required[i]<=0)) return false;
        }
        for (int i=0; i<4; ++i) q.nCheckKillNpcCnt[i]=r.required[i];
        return true;
    }
    return false;
}
}
