#ifndef CQYH_ARCHER_RAPID_POLICY_H
#define CQYH_ARCHER_RAPID_POLICY_H
#include <map>
class CBullet;
namespace cqyh::archer {
// All gameplay bullets run on the simulation thread. Keep this transient
// policy outside persisted entity layouts, and clear it on reuse/completion.
inline std::map<const CBullet*, int>& RapidRates(){
    // Entity pools may finish after TLS/container destructors during shutdown.
    // Keep the empty registry alive until process exit; entries are removed by
    // bullet UnInit and Init, so runtime storage stays bounded by live bullets.
    static thread_local auto* rates = new std::map<const CBullet*, int>();
    return *rates;
}
struct RapidPending { unsigned caster=0; int skill=0; int rate=10000; };
inline thread_local RapidPending rapidPending;
struct RapidScope {
    RapidPending previous;
    RapidScope(unsigned caster,int skill,int rate):previous(rapidPending) { rapidPending={caster,skill,rate}; }
    ~RapidScope(){rapidPending=previous;}
};
inline void ResetRapid(const CBullet* bullet){RapidRates().erase(bullet);}
inline void MarkRapid(const CBullet* bullet,int rate){if(rate<10000)RapidRates()[bullet]=rate;}
inline void CaptureRapid(const CBullet* bullet,unsigned caster,int skill){
    if(rapidPending.caster==caster && rapidPending.skill==skill)MarkRapid(bullet,rapidPending.rate);
}
inline long long ScaleRapid(const CBullet* bullet,long long value){
    auto& rates=RapidRates();auto it=rates.find(bullet);return it==rates.end()?value:value*it->second/10000;
}
}
#endif
