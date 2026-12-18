#include "stdafx.h"
#include "ws_island_faction.h"
#include "ws_chapter_mechanics.h"

#include "ai_processor.h"
#include "game_world.h"
#include "npc.h"
#include "npc_data.h"
#include "aura_instance.h"
#include "role.h"
#include "scene.h"
#include "spell_config.h"

#include <array>
#include <map>
#include <vector>

namespace cqyh::chapter_mechanics {
namespace {
enum class Encounter { Other, DragonHeir, FireDragon, DragonPrince, CrimsonKing, IslandTree };

struct Summon {
    UINT32 id;
    CNpc* actor;
    INT64 expires;
};

struct Fight {
    Encounter encounter;
    CScene* scene;
    INT64 nextCheck{};
    INT64 summonReady{};
    INT64 flightReady{};
    INT64 tookOff{};
    INT64 nextRain{};
    INT64 protectionReady{};
    INT64 frostReady{};
    INT64 sacrificeAt{};
    INT64 vineReady{};
    INT64 lifeStealReady{};
    bool airborne{};
    bool princeSummoned{};
    std::array<INT32,4> princeRageBonus{};
    bool princeEnraged{};
    bool crimsonSplit{};
    UINT32 crimsonEcho{};
    std::vector<Summon> summons;
};

constexpr int FireDragonTakeoff=4108;
constexpr int FireDragonRain=4107;
constexpr int FireDragonLand=4109;
constexpr int FireDragonCall=4110;
constexpr int DragonHeirCall=3909;
constexpr int DragonHeirProtection=3910;
constexpr int PrinceCall=4797;
constexpr int PrinceSacrifice=4796;
constexpr int PrinceRage=4798;
constexpr int DragonHeirGuard=2552;
constexpr int FireDragonSlave=2832;
constexpr int SeaHammer=1533;
constexpr int SeaMage=1534;
constexpr int FreezeAura=39041;
constexpr int DeepFreezeAura=39042;
constexpr int FrostProtectionAura=39100;
constexpr int CrimsonEcho=2968;
constexpr int CrimsonTentacle=2969;
constexpr std::array RageAttributes{catPhyAtk,catMaxPhyAtk,catMagAtk,catMaxMagAtk};

std::map<UINT32, Fight> activeFights;

Encounter Identify(CNpc* npc)
{
    if (!npc->GetNpcData() || !npc->GetScene() || npc->GetHostID() ||
        npc->IsSummoned() || npc->IsPet())
        return Encounter::Other;
    const int scene=npc->GetScene()->GetSceneTempID();
    switch (npc->GetNpcData()->nTemplateID) {
    case 2542: return scene==115 ? Encounter::DragonHeir : Encounter::Other;
    case 2730: return scene==126 ? Encounter::FireDragon : Encounter::Other;
    case 5842: return scene==230 ? Encounter::DragonPrince : Encounter::Other;
    case 2967: return scene==134 ? Encounter::CrimsonKing : Encounter::Other;
    case 2788: case 2789: return scene==106 ? Encounter::IslandTree : Encounter::Other;
    default: return Encounter::Other;
    }
}

bool Alive(CNpc* npc)
{
    return !npc->IsDead() && !npc->IsDeleteSelf() && npc->GetHp()>0;
}

CCharacter* Enemy(CNpc* boss)
{
    auto* ai=boss->GetAIProcessor();
    auto* target=ai ? CGameWorld::GetInstance().FindValidCharacter(ai->GetTargetID()) : nullptr;
    if (!target)
        target=boss->GetThreatList().GetFirstTarget();
    if (!target || target->IsDead() || target->GetScene()!=boss->GetScene() ||
        !boss->CanAttack(target))
        return nullptr;
    const auto range=INT64(16)*GRID_WIDTH;
    return boss->GetDistance3D(target)<=range*range ? target : nullptr;
}

bool Cast(CNpc* boss, int id, CCharacter* target)
{
    auto* skill=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(id,0,0);
    if (!skill)
        return false;
    if (!target)
        target=boss;
    return boss->CastInstantSpell(boss,skill,target,target->GetX(),target->GetY(),target->GetZ())==errSuccess;
}

CNpc* Current(const Summon& summon, CNpc* boss)
{
    auto* found=CGameWorld::GetInstance().FindNpc(summon.id);
    if (found==summon.actor && found->GetHostID()==boss->GetObjID() &&
        found->GetScene()==boss->GetScene() && Alive(found))
        return found;
    return nullptr;
}

void KeepLiveAdds(CNpc* boss, Fight& fight, INT64 frame)
{
    std::erase_if(fight.summons,[=](const Summon& summon) {
        auto* actor=Current(summon,boss);
        if (actor && frame>=summon.expires) {
            actor->DeleteSelf();
            return true;
        }
        return !actor;
    });
}

int RemoveAdds(CNpc* boss, Fight& fight)
{
    int consumed=0;
    for (const auto& summon : fight.summons) {
        if (auto* owned=Current(summon,boss)) {
            owned->DeleteSelf();
            ++consumed;
        }
    }
    fight.summons.clear();
    return consumed;
}

UINT32 Spawn(CNpc* boss, Fight& fight, CCharacter* enemy, int templateId, unsigned slot, INT64 now, int lifetime=50)
{
    constexpr std::array<std::array<int,2>,24> offsets{{
        {{ 2,-2}}, {{-2, 2}}, {{ 2, 2}}, {{-2,-2}},
        {{ 4,-2}}, {{-4, 2}}, {{ 4, 2}}, {{-4,-2}},
        {{ 5, 3}}, {{ 4,-1}}, {{ 1,-4}}, {{-4,-4}},
        {{-5, 2}}, {{-4,-5}}, {{ 2,-4}}, {{ 3, 4}},
        {{-5, 5}}, {{-3, 3}}, {{-6, 0}}, {{-4, 0}},
        {{-6,-2}}, {{ 0,-2}}, {{ 7, 0}}, {{ 5, 1}}
    }};
    auto* scene=boss->GetScene();
    for (unsigned i=0; i<offsets.size(); ++i) {
        const auto& offset=offsets[(i+slot)%offsets.size()];
        const INT64 x=boss->GetX()+offset[0]*GRID_WIDTH;
        const INT64 y=boss->GetY()+offset[1]*GRID_WIDTH;
        const ZONE_DATA* zone=nullptr;
        const GRID_DATA* cell=nullptr;
        if (!scene->GetLowerGrid(x,y,boss->GetZ()+GRID_WIDTH,zone,cell) ||
            !cell || cell->bBlockMove || cell->bOutOfPoly)
            continue;
        if (std::any_of(fight.summons.begin(),fight.summons.end(),[&](const Summon& summon) {
                auto* actor=Current(summon,boss);
                return actor && actor->GetX()==x && actor->GetY()==y;
            }))
            continue;
        auto* add=scene->SpawnNpc(templateId,x,y,cell->uHighLayer*GRID_LAYER_HEIGHT,
            boss->GetFaceDirection(),boss->GetObjID(),nullptr);
        if (!add)
            continue;
        add->SetIsSummoned(TRUE);
        add->SetGenerateDrop(FALSE);
        if (enemy && add->CanAttack(enemy)) {
            add->GetThreatList().ModifyThreatValue(enemy,100);
            if (auto* ai=add->GetAIProcessor())
                ai->SetTargetID(enemy->GetObjID());
        }
        const auto expires=lifetime ? now+lifetime*GAME_FPS : INT64_MAX;
        fight.summons.push_back({add->GetObjID(),add,expires});
        return add->GetObjID();
    }
    return false;
}

CAuraInstance* AddAura(CNpc* boss, CCharacter* target, int id, int durationMs, int spell)
{
    auto* aura=CSpellConfig::GetInstance().FindAuraTemplate(id);
    if (!aura)
        return nullptr;
    ExtraParam params{};
    return target->AppendAura(aura,boss,boss->GetObjID(),&params,
        durationMs*GAME_FPS/1000,1,spell,0);
}

void FrostField(CNpc* boss, bool protection)
{
    const INT64 range=INT64(5)*GRID_WIDTH;
    auto affect=[&](CRole* role) -> BOOL {
        if (role->IsDead() || !boss->CanAttack(role) || boss->GetDistance3D(role)>range*range)
            return TRUE;
        if (protection) {
            int delta=g_GetDirection(boss->GetX(),boss->GetY(),role->GetX(),role->GetY())-
                boss->GetFaceDirection();
            delta=(delta+MAX_DIRECTION_COUNT*2)%MAX_DIRECTION_COUNT;
            if (delta>MAX_DIRECTION_COUNT/8 && delta<MAX_DIRECTION_COUNT*7/8)
                return TRUE;
            auto* frozen=role->GetFirstAura(FreezeAura);
            if (frozen && frozen->GetCasterID()==boss->GetObjID()) {
                role->ReduceAuraStack(frozen,2);
                AddAura(boss,role,FrostProtectionAura,2500,DragonHeirProtection);
            }
            return TRUE;
        }
        if (!role->GetFirstAura(DeepFreezeAura) && !role->GetFirstAura(FrostProtectionAura)) {
            auto* frozen=AddAura(boss,role,FreezeAura,5000,39040);
            if (frozen && frozen->GetStackCount()>=30) {
                role->RemoveAura(frozen,TRUE);
                AddAura(boss,role,DeepFreezeAura,10000,39040);
            }
        }
        return TRUE;
    };
    boss->GetScene()->TraverseRole(affect);
}

void DragonHeir(CNpc* boss, Fight& fight, CCharacter* enemy, INT64 now)
{
    if (now>=fight.summonReady && fight.summons.empty() && g_Random(1,100)<=20 &&
        Cast(boss,DragonHeirCall,enemy)) {
        fight.summonReady=now+60*GAME_FPS;
        for (unsigned i=0;i<4;++i)
            Spawn(boss,fight,enemy,DragonHeirGuard,i,now);
        return;
    }
    if (now>=fight.frostReady) {
        fight.frostReady=now+2*GAME_FPS;
        FrostField(boss,false);
    }
    if (now>=fight.protectionReady && Cast(boss,DragonHeirProtection,enemy)) {
        fight.protectionReady=now+65*GAME_FPS;
        FrostField(boss,true);
    }
}

void FireDragon(CNpc* boss, Fight& fight, CCharacter* enemy, INT64 now)
{
    if (fight.airborne) {
        const auto duration=now-fight.tookOff;
        if (duration>=13*GAME_FPS) {
            Cast(boss,FireDragonLand,nullptr);
            boss->DecControlCount(cclInvincible);
            AddAura(boss,boss,41083,1000,FireDragonLand);
            fight.airborne=false;
            return;
        }
        if (duration>=5*GAME_FPS && now>=fight.nextRain) {
            if (enemy)
                Cast(boss,FireDragonRain,enemy);
            fight.nextRain=now+GAME_FPS;
        }
        return;
    }
    if (fight.tookOff) {
        if (now>=fight.tookOff+3*GAME_FPS) {
            boss->IncControlCount(cclInvincible);
            AddAura(boss,boss,41080,10000,FireDragonTakeoff);
            fight.airborne=true;
        }
        return;
    }
    if (!enemy)
        return;
    if (now>=fight.flightReady && Cast(boss,FireDragonTakeoff,nullptr)) {
        boss->Stand(TRUE);
        fight.tookOff=now;
        fight.flightReady=now+60*GAME_FPS;
        fight.nextRain=now+5*GAME_FPS;
        return;
    }
    if (now>=fight.summonReady && fight.summons.empty() && g_Random(1,100)<=10 &&
        Cast(boss,FireDragonCall,enemy)) {
        fight.summonReady=now+60*GAME_FPS;
        Spawn(boss,fight,enemy,FireDragonSlave,0,now);
    }
}

void DragonPrince(CNpc* boss, Fight& fight, CCharacter* enemy, INT64 now)
{
    const INT64 hp=INT64(boss->GetHp())*100;
    const INT32 maximum=boss->GetAttr(catMaxHp);
    if (!fight.princeSummoned && hp<=INT64(maximum)*70 && Cast(boss,PrinceCall,enemy)) {
        fight.princeSummoned=true;
        Spawn(boss,fight,enemy,SeaHammer,0,now);
        Spawn(boss,fight,enemy,SeaMage,1,now);
        fight.sacrificeAt=now+8*GAME_FPS;
        return;
    }
    if (fight.sacrificeAt && now>=fight.sacrificeAt) {
        if (fight.summons.empty()) {
            fight.sacrificeAt=0;
        } else if (Cast(boss,PrinceSacrifice,nullptr)) {
            fight.sacrificeAt=0;
            const int consumed=RemoveAdds(boss,fight);
            if (consumed)
                boss->ChangeHp(static_cast<int>(INT64(maximum)*5*consumed/100),cdrInvalid);
        }
        return;
    }
    if (!fight.princeEnraged && hp<=INT64(maximum)*35 && Cast(boss,PrinceRage,enemy)) {
        fight.princeEnraged=true;
        for (unsigned i=0;i<RageAttributes.size();++i) {
            const int attr=RageAttributes[i];
            fight.princeRageBonus[i]=boss->GetAttr(attr)/4;
            boss->GetAttrList().AddAttrA(boss,attr,fight.princeRageBonus[i]);
        }
    }
}

void IslandTree(CNpc* boss, Fight& fight, CCharacter* enemy, INT64 now)
{
    const bool blood=boss->GetNpcData()->nTemplateID==2788;
    if (now>=fight.summonReady && fight.summons.empty() && g_Random(1,100)<=10 &&
        Cast(boss,blood?4025:4044,nullptr)) {
        fight.summonReady=now+60*GAME_FPS;
        for (unsigned slot=0;slot<20;++slot)
            Spawn(boss,fight,enemy,blood?2764:2763,slot,now,0);
        return;
    }
    if (now>=fight.lifeStealReady && g_Random(1,100)<=20 && Cast(boss,blood?4024:4043,nullptr)) {
        fight.lifeStealReady=now+60*GAME_FPS;
        AddAura(boss,boss,20171,12000,blood?4024:4043);
        return;
    }
    if (now>=fight.vineReady && g_Random(1,100)<=(blood?30:40) &&
        Cast(boss,blood?4023:4042,enemy)) {
        fight.vineReady=now+2500*GAME_FPS/1000;
        const auto reach=INT64(8)*GRID_WIDTH;
        auto hit=[&](CRole* role)->BOOL {
            if (!role->IsDead() && boss->CanAttack(role) && boss->GetDistance3D(role)<=reach*reach)
                Cast(boss,40141,role);
            return TRUE;
        };
        boss->GetScene()->TraverseRole(hit);
    }
}

void CrimsonKing(CNpc* boss, Fight& fight, CCharacter* enemy, INT64 now)
{
    // Green provides identities and effect assets but no executable phase rules.
    // The echo is part of this fight. Only the scheduled boss can award loot.
    constexpr int EchoThreshold=50;
    constexpr int TentacleCooldown=24;
    constexpr int SplitAnimation=4351;
    constexpr int TentacleAnimation=4349;
    if (fight.crimsonEcho) {
        const bool live=std::any_of(fight.summons.begin(),fight.summons.end(),
            [&](const Summon& add) { return add.id==fight.crimsonEcho; });
        if (!live) {
            boss->DecControlCount(cclInvincible);
            fight.crimsonEcho=0;
        }
        return;
    }
    if (!enemy || boss->IsCasting())
        return;
    if (!fight.crimsonSplit && INT64(boss->GetHp())*100<=INT64(boss->GetAttr(catMaxHp))*EchoThreshold &&
        Cast(boss,SplitAnimation,nullptr)) {
        fight.crimsonEcho=Spawn(boss,fight,enemy,CrimsonEcho,0,now,0);
        if (fight.crimsonEcho) {
            fight.crimsonSplit=true;
            boss->IncControlCount(cclInvincible);
            boss->Stand(TRUE);
        }
        return;
    }
    if (now>=fight.summonReady && fight.summons.empty() && Cast(boss,TentacleAnimation,nullptr)) {
        fight.summonReady=now+TentacleCooldown*GAME_FPS;
        Spawn(boss,fight,enemy,CrimsonTentacle,0,now,16);
        Spawn(boss,fight,enemy,CrimsonTentacle,1,now,16);
    }
}
}

void Tick(CNpc* boss)
{
    const Encounter encounter=Identify(boss);
    if (encounter==Encounter::Other || !Alive(boss))
        return;
    const auto now=CGameWorld::GetInstance().GetGameFrame();
    auto it=activeFights.find(boss->GetObjID());
    if (it!=activeFights.end() && now<it->second.nextCheck)
        return;
    auto* enemy=Enemy(boss);
    if (it==activeFights.end()) {
        if (!enemy)
            return;
        it=activeFights.emplace(boss->GetObjID(),Fight{encounter,boss->GetScene()}).first;
        it->second.flightReady=now+10*GAME_FPS;
        it->second.summonReady=now+8*GAME_FPS;
        it->second.protectionReady=now+15*GAME_FPS;
    }
    auto& fight=it->second;
    fight.nextCheck=now+GAME_FPS;
    KeepLiveAdds(boss,fight,now);
    if (encounter==Encounter::FireDragon) {
        const bool wasAirborne=fight.airborne;
        FireDragon(boss,fight,enemy,now);
        if (wasAirborne && !fight.airborne)
            fight.tookOff=0;
    } else if (encounter==Encounter::CrimsonKing) {
        CrimsonKing(boss,fight,enemy,now);
    } else if (enemy && !boss->IsCasting()) {
        if (encounter==Encounter::DragonHeir)
            DragonHeir(boss,fight,enemy,now);
        else if (encounter==Encounter::IslandTree)
            IslandTree(boss,fight,enemy,now);
        else
            DragonPrince(boss,fight,enemy,now);
    }
}

bool PauseAI(CCharacter* actor)
{
    if (actor->GetObjType()!=otNpc)
        return false;
    const auto fight=activeFights.find(actor->GetObjID());
    return fight!=activeFights.end() && (fight->second.tookOff || fight->second.crimsonEcho);
}

void Finished(CNpc* boss)
{
    const auto fight=activeFights.find(boss->GetObjID());
    if (fight==activeFights.end())
        return;
    RemoveAdds(boss,fight->second);
    if (fight->second.airborne || fight->second.crimsonEcho)
        boss->DecControlCount(cclInvincible);
    for (unsigned i=0;i<RageAttributes.size();++i) {
        const auto value=fight->second.princeRageBonus[i];
        if (value)
            boss->GetAttrList().AddAttrA(boss,RageAttributes[i],-value);
    }
    activeFights.erase(fight);
}
}
