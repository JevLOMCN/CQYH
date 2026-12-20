#pragma once
#include <array>
#include <cstdint>
class CRole;

namespace cqyh::pickup {
enum class Source { Client, Auto };
enum class Status { Applied, Duplicate, Missing, Failed };
struct Scope {
    unsigned role, session;
    int map, instance;
    bool operator==(const Scope& b) const {
        return role==b.role && session==b.session && map==b.map && instance==b.instance;
    }
};
struct Outcome { Status status; int code; Source first; };
struct Receipts {
    struct Entry { unsigned id{}, frame{}; Source source{}; };
    Scope owner{};
    std::array<Entry,16> recent{};
    unsigned cursor{};
    // Only successful removals can absorb a late request. Always let a live
    // object go through the native authority, including after ID reuse.
    template<class Apply>
    Outcome submit(Scope scope,unsigned id,Source source,unsigned frame,unsigned ttl,
                   bool live,int success,int missing,Apply apply) {
        if(!(owner==scope)){owner=scope;recent={};cursor=0;}
        for(auto& entry:recent)if(id && entry.id==id){
            if(!live && frame-entry.frame<ttl)return {Status::Duplicate,success,entry.source};
            entry={};
        }
        if(!live)return {Status::Missing,missing,source};
        const int code=apply();
        if(code!=success)return {Status::Failed,code,source};
        recent[cursor++%recent.size()]={id,frame,source};
        return {Status::Applied,success,source};
    }
};
int Submit(CRole* role,unsigned id,Source source);
bool ShouldResyncPosition(CRole* role,unsigned id);

// Picking up needs exclusive use of the grid, including in a shared town.
inline bool Occupied(unsigned refs,bool ownGrid){return refs>(ownGrid?1u:0u);}
struct Wait {
    unsigned id{}, since{};
    bool defer(unsigned candidate,unsigned frame,unsigned maxFrames){
        if(id!=candidate){id=candidate;since=frame;}
        return frame-since<maxFrames;
    }
};
}
