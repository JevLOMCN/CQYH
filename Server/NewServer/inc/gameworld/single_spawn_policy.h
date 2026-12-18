#ifndef CQYH_SINGLE_SPAWN_POLICY_H
#define CQYH_SINGLE_SPAWN_POLICY_H
#include <array>
#include <cstddef>
namespace cqyh::scene {
template<std::size_t Capacity>
bool RegisterSingleSpawnId(std::array<bool,Capacity>& used,int id) {
    if(id<0 || static_cast<std::size_t>(id)>=Capacity || used[id])return false;
    used[id]=true;return true;
}
}
#endif
