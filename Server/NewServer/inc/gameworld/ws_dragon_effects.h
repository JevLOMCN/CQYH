#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>
#include <fstream>
#include <sstream>
#include <string>
class CRole;
class CCharacter;
class CSpell;
class CBullet;
class CAuraInstance;
class CNpc;
namespace cqyh { namespace dragon {
struct ActiveEffect { int id=0,value=0; };
using ActiveEffects=std::vector<ActiveEffect>;
struct CatalogEntry {
    int id,clsMask,side,width,weight;
    std::array<int,4> min,max,power,wireID;
};
#include "ws_dragon_effect_catalog.generated.h"
inline const auto& Catalog(){
    static const auto rows=[](){
        std::array<CatalogEntry,sizeof(Entries)/sizeof(Entries[0])> out{};
        for(std::size_t i=0;i<out.size();++i)out[i]=Entries[i];
        std::ifstream file("commonconfig/setting/dragon_guard_defaults.txt");std::string line,extra;
        while(std::getline(file,line)){
            if(line.empty()||line[0]=='#')continue;
            int id=0,quality=0,lo=0,hi=0,weight=0;std::istringstream row(line);
            if(!(row>>id>>quality>>lo>>hi>>weight)||row>>extra||quality<1||quality>4||lo>hi||lo<-10000000||hi>10000000||weight<1||weight>1000000)continue;
            for(auto& e:out)if(e.id==id&&e.wireID[quality-1]){e.min[quality-1]=lo;e.max[quality-1]=hi;e.weight=weight;break;}
        }return out;
    }();return rows;
}
inline const CatalogEntry* FindEffect(int id) {
    id%=100000;
    const auto& rows=Catalog();std::size_t lo=0,hi=rows.size();
    while(lo<hi){const auto mid=(lo+hi)/2;if(rows[mid].id<id)lo=mid+1;else hi=mid;}
    return lo<rows.size()&&rows[lo].id==id?&rows[lo]:nullptr;
}
inline std::pair<int,int> Range(int id,int quality) {
    const auto* e=FindEffect(id);return e&&quality>=1&&quality<=4?std::make_pair(e->min[quality-1],e->max[quality-1]):std::make_pair(0,0);
}
inline int Quality(int wireID) {const auto* e=FindEffect(wireID);if(e)for(int q=0;q<4;++q)if(e->wireID[q]==wireID)return q+1;return 0;}
inline int QualityOf(int wireID){return Quality(wireID);}
inline int WireID(int base,int quality){const auto* e=FindEffect(base);return e&&quality>=1&&quality<=4?e->wireID[quality-1]:0;}
const ActiveEffects& ActiveFor(CRole* role);
inline int Value(const ActiveEffects& effects,int id){std::int64_t n=0;for(const auto& e:effects)if(e.id%100000==id%100000)n+=e.value;return int(n>2147483647?2147483647:n<-2147483647?-2147483647:n);}
// Called only at the actual native event. No client attribute or proc request
// can cause a dragon effect without server-owned, equipped active entries.
void Outgoing(CBullet* bullet);
void Incoming(CBullet* bullet);
void DashStarted(CCharacter* actor);
void AfterHit(CBullet* bullet,int actualDamage);
void Healing(CBullet* bullet);
void Committed(CCharacter* caster,CSpell* spell);
void CooldownWritten(CCharacter* caster,CSpell* spell);
void AuraPrepared(CAuraInstance* aura,CCharacter* caster,CCharacter* target);
void AuraApplied(CAuraInstance* aura,CCharacter* caster,CCharacter* target);
void AuraRemoved(CAuraInstance* aura,CCharacter* target);
void Summoned(CRole* owner,CNpc* summon,int spellID);
int TriggerBonus(CCharacter* owner,int spellID,int auraID=0);
bool BulletTriggerRoll(CBullet* bullet,int baseChance,int roll);
bool CharTriggerRoll(CCharacter* actor,int baseChance,int roll);
bool PetTriggerRoll(CCharacter* actor,int baseChance);
bool BloodClawMonster(CCharacter* actor,CCharacter* target);
bool BloodClawTarget(CBullet* bullet);
int CharmDuration(CCharacter* owner,int durationMs);
int EquipmentRequirement(CRole* role,int required);
void Attributes(const ActiveEffects& effects,int cls,std::array<int,128>& attrs);
void EffectTick(CRole* role);
void ForgetEffects(CRole* role);
int MagicHitBonus(CCharacter* owner);
void CrystalConsumed(CCharacter* owner,int manaSpent);
void ResetBullet(CBullet* bullet);
void CreatedBullet(CBullet* bullet,CCharacter* actor);
bool IsEffectDamage(CBullet* bullet);
bool IsEffectCopy(CCharacter* actor,CSpell* spell);
void ResetAura(CAuraInstance* aura);
int DotDamage(CAuraInstance* aura,CCharacter* caster,CCharacter* target,int damage);
int HotHealing(CAuraInstance* aura,CCharacter* caster,int healing);
void ElementTriggered(CCharacter* owner);
}}
