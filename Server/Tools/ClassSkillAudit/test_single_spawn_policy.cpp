#include "single_spawn_policy.h"
#include <cassert>
int main() {
    std::array<bool,1024> used{};
    assert(!cqyh::scene::RegisterSingleSpawnId(used,-1));
    assert(!cqyh::scene::RegisterSingleSpawnId(used,1024));
    assert(!cqyh::scene::RegisterSingleSpawnId(used,905657));
    assert(cqyh::scene::RegisterSingleSpawnId(used,0));
    assert(cqyh::scene::RegisterSingleSpawnId(used,1023));
    assert(!cqyh::scene::RegisterSingleSpawnId(used,1023));
    assert(cqyh::scene::RegisterSingleSpawnId(used,2));
    assert(!used[1] && used[0] && used[2] && used[1023]);
}
