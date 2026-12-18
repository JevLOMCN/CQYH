#pragma once
#include <cstdint>
#include "ws_mount_protocol.h"
#include "ws_inventory_protocol.h"
#include <optional>
#include <unordered_map>
namespace cqyh::ws {
// Owned exclusively by the Gate main event loop; no account HTTP worker access.
class PlayerContext {
    struct Player {std::uint32_t role;std::uint8_t level;std::uint32_t scene=0;MountState mounts;RuneRefinementState refinement;};
    std::unordered_map<std::uint32_t,Player> sessions;
    std::unordered_map<std::uint32_t,std::uint32_t> roles;
public:
    RuneRefinementState* Refinement(std::uint32_t session){auto p=sessions.find(session);return p==sessions.end()?nullptr:&p->second.refinement;}
    MountState* Mounts(std::uint32_t session){
        auto p=sessions.find(session);return p==sessions.end()?nullptr:&p->second.mounts;
    }
    void Forget(std::uint32_t session){
        auto p=sessions.find(session);if(p==sessions.end())return;
        auto owner=roles.find(p->second.role);
        if(owner!=roles.end()&&owner->second==session)roles.erase(owner);
        sessions.erase(p);
    }
    void Observe(std::uint32_t session,std::uint32_t role,std::uint8_t level){
        Forget(session);if(!session||!role||role==0xffffffffu||!level)return;
        auto previous=roles.find(role);
        if(previous!=roles.end())Forget(previous->second);
        sessions.emplace(session,Player{role,level});sessions.at(session).mounts.role=role;roles[role]=session;
    }
    void LevelUp(std::uint32_t role,std::uint8_t level){
        if(!level)return;auto owner=roles.find(role);if(owner==roles.end())return;
        auto p=sessions.find(owner->second);if(p!=sessions.end())p->second.level=level;
    }
    void EnterScene(std::uint32_t session,std::uint32_t scene){
        auto p=sessions.find(session);if(p!=sessions.end())p->second.scene=scene;
    }
    std::optional<std::uint32_t> Scene(std::uint32_t session)const{
        auto p=sessions.find(session);if(p==sessions.end()||!p->second.scene)return std::nullopt;
        return p->second.scene;
    }
    std::optional<std::int32_t> Level(std::uint32_t role)const{
        auto owner=roles.find(role);if(owner==roles.end())return std::nullopt;
        auto p=sessions.find(owner->second);if(p==sessions.end())return std::nullopt;
        return p->second.level;
    }
};
}
