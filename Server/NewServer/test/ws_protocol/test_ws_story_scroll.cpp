#include <cassert>
#include <set>
constexpr int errSuccess = 0;
#include "../../src/gameworld/object/ws_story_scroll.h"

using namespace cqyh::story_scroll;
struct MockAchievements {
    std::set<int> obtained, completed;
    int CanComplete(int id) const {
        if (completed.count(id)) return 1;
        for (auto e : entries) {
            if (id == e.achievement && !obtained.count(e.item)) return 1;
            if (id == e.collection && !completed.count(e.achievement)) return 1;
        }
        return errSuccess;
    }
    void Complete(int id) { assert(CanComplete(id)==errSuccess); assert(completed.insert(id).second); }
};

struct Group {
    bool m_bEnabled=true;
    int m_nDataCount=1;
    struct { int m_nItemID=90177, m_nWeight=1, m_nCountMin=1, m_nCountMax=1; } m_DropData[1];
};
int main() {
    Group group;
    assert(DirectItem(1,1000000,&group)==90177);
    assert(!DirectItem(2,1000000,&group));
    assert(!DirectItem(1,999999,&group));
    group.m_nDataCount=2; assert(!DirectItem(1,1000000,&group));
    group.m_nDataCount=1; group.m_bEnabled=false; assert(!DirectItem(1,1000000,&group));
    group.m_bEnabled=true; group.m_DropData[0].m_nItemID=90175;
    assert(!DirectItem(1,1000000,&group));
    MockAchievements list;
    OnAcquired(list,90177); assert(list.completed.empty());
    for (auto e : entries) {
        list.obtained.insert(e.item);
        OnAcquired(list,e.item);
        assert(list.completed.count(e.achievement));
        OnAcquired(list,e.item);
        if(e.item==90177) assert(!list.completed.count(60));
    }
    assert(list.completed.size()==17);
}
