#include "stdafx.h"
#include "ws_strengthen_effects.h"
#include "sorcerer_summon.h"
#include "role.h"
#include "message_handler.h"
#include "npc.h"
#include "region.h"
#include "scene.h"
#include "game_world.h"
#include "spell_instance.h"
#include "spell_config.h"
#include "target_scanner.h"
#include "ai_processor.h"
#include "attr_modifier.h"
#include "spell_slot.h"
#include "spell_set.h"
#include "tabfile.h"
#include "sorcerer_summon_policy.h"
#include <map>

namespace cqyh { namespace sorcerer_summon {
namespace {
// USER-AUTHORIZED TEMPORARY RECONSTRUCTION PARAMETERS, not recovered author
// values. Keep these synchronized with the candidate manifest.
const int ScheduleMs = 250;
const int ProactiveGrids = 8;
const int ScanMs = 500;
const int AcquisitionGrids = 20;
const int FollowGrids = 2;
const int MaximumSouls = 3; // recovered original3203 description
struct State {
    CNpc* npc;
    CRole* owner;
    CScene* scene;
    UINT32 ownerId;
    int expires;
    int nextAction;
    int attack;
    int rune;
    bool exploding;
    bool exploded;
    INT64 impactX, impactY, impactZ;
    UINT32 target{};int nextScan{},nextMove{};INT64 moveX{},moveY{};
};
// NPC/role destructors call this module during engine shutdown. Give the
// registries process lifetime, avoiding cross-TU static destruction order.
std::map<UINT32, State>& states = *new std::map<UINT32, State>;
struct OwnerState { CRole* owner; int ready; UINT32 lastVictim; int lastFrame; };
std::map<UINT32, OwnerState>& owners = *new std::map<UINT32, OwnerState>;

const RunePolicy* Policies() {
    static RunePolicy policy[4];
    static bool loaded = false;
    if (loaded) return policy;
    loaded = true;
    for (int i = 0; i < 4; ++i) policy[i] = DefaultRunePolicy[i];
    CTabFile table;
    if (table.Init("commonconfig/setting/sorcerer_summon.txt", 0) && table.GetRowCount() == 4) {
        RunePolicy candidate[4]{}; bool valid = true;
        for (int i = 0; i < 4; ++i) {
            int rune = -1;
            valid = table.ReadData("Rune", i, rune) && rune == i && valid;
            auto& p = candidate[i];
            valid = table.ReadData("Chance", i, p.chance) && valid;
            valid = table.ReadData("PassiveIntervalMs", i, p.passiveIntervalMs) && valid;
            valid = table.ReadData("LifetimeMs", i, p.lifetimeMs) && valid;
            valid = table.ReadData("ExplosionGrids", i, p.explosionGrids) && valid;
            valid = table.ReadData("ExplosionTargets", i, p.explosionTargets) && valid;
            valid = ValidPolicy(p, i) && valid;
        }
        valid = candidate[2].lifetimeMs > candidate[0].lifetimeMs && valid;
        if (valid) for (int i = 0; i < 4; ++i) policy[i] = candidate[i];
        else CRI("sorcerer_summon invalid policy; reconstructed defaults retained");
    }
    INF("sorcerer_summon reconstructed policy chance=%d/%d/%d/%d lifetime=%d/%d/%d/%d rune1_interval=%d",
        policy[0].chance, policy[1].chance, policy[2].chance, policy[3].chance,
        policy[0].lifetimeMs, policy[1].lifetimeMs, policy[2].lifetimeMs, policy[3].lifetimeMs,
        policy[1].passiveIntervalMs);
    return policy;
}

bool Equipped(CRole* owner) {
    if (!owner || owner->GetClass() != clsSorcerer) return false;
    for (int i = qssSlotBegin; i < qssSlotCount; ++i) {
        CSpellSlot* slot = owner->GetSpellSlot(i);
        if (slot && !slot->IsLocked() && slot->GetMainSpellID() == 3203) return true;
    }
    return false;
}

bool ValidOwner(const State& state) {
    CRole* owner = CGameWorld::GetInstance().FindRole(state.ownerId);
    return owner == state.owner && owner && owner->GetState() == rsPlaying &&
        !owner->IsLoading() && !owner->IsDead() && owner->GetHp() > 0 &&
        owner->GetScene() == state.scene;
}
bool ValidNpc(UINT32 id, const State& state) {
    return CGameWorld::GetInstance().FindNpc(id) == state.npc &&
        state.npc->GetHostID() == state.ownerId &&
        state.npc->GetScene() == state.scene && !state.npc->IsDeleteSelf();
}
void Prune() {
    const int now = CGameWorld::GetInstance().GetGameFrame();
    for (auto it = states.begin(); it != states.end();) {
        if (!ValidNpc(it->first, it->second)) { it = states.erase(it); continue; }
        if (!ValidOwner(it->second) || it->second.npc->IsDead() || now >= it->second.expires) {
            it->second.npc->DeleteSelf();
            it = states.erase(it);
        } else ++it;
    }
}
}

namespace {
int Spawn(CRole* owner, int rune, int level, bool passive) {
    if (!owner || owner->GetClass() != clsSorcerer || owner->GetState() != rsPlaying ||
        owner->IsLoading() || owner->IsDead() || !owner->GetScene()) return mrcFalse;
    if (rune < 0 || rune > 3) return mrcFalse;
    const RunePolicy& policy = Policies()[rune];
    Prune();
    int count = 0;
    for (const auto& entry : states) if (entry.second.owner == owner &&
        entry.second.ownerId == owner->GetObjID()) ++count;
    if (count >= MaximumSouls) {
        if (!passive) owner->Say(owner->GetObjID(), cltNormal, "最多只能同时驾驭三名战魂。");
        INF("sorcerer_summon cap owner=%u count=%d passive=%d", owner->GetObjID(), count, passive);
        return mrcFalse;
    }
    CScene* scene = owner->GetScene();
    CNpc* npc = NULL;
    // Only recovered war-soul templates; no skeleton/tiger replacement. Scene
    // spawn still validates walkable ground and live character occupancy.
    for (int offset = 0; offset < 8 && !npc; ++offset) {
        const int direction = (owner->GetFaceDirection() * 8 / MAX_DIRECTION_COUNT + offset) % 8;
        const INT64 x = owner->GetX() + g_nAdjacentX[direction] * GRID_WIDTH;
        const INT64 y = owner->GetY() + g_nAdjacentY[direction] * GRID_WIDTH;
        const ZONE_DATA* zone = NULL;
        const GRID_DATA* grid = NULL;
        if (!scene->GetLowerGrid(x, y, owner->GetZ() + GRID_WIDTH, zone, grid) ||
            !grid || grid->bBlockMove || grid->bOutOfPoly) continue;
        npc = scene->SpawnNpc(2486 + rune, x, y, grid->uHighLayer * GRID_LAYER_HEIGHT,
            owner->GetFaceDirection(), owner->GetObjID(), NULL);
    }
    if (!npc) return mrcFalse;
    npc->SetIsSummoned(TRUE);
    // Native CNpc::Die gates XP/reputation/quest/achievement/scene rewards and
    // item generation on this flag, including deaths caused by other players.
    npc->SetGenerateDrop(FALSE);
    npc->SetHighestSpellLevel(level);
    if (npc->GetAIProcessor()) npc->GetAIProcessor()->SetFollowParam(owner->GetObjID(), 0, -GRID_WIDTH, TRUE);
    // Locomotion follows the real owner rather than importing a foreign AI's
    // numeric speeds. Combat attributes remain the recovered NPC pattern.
    npc->GetAttrList().SetAttrA(npc, catWalkSpeed, owner->GetAttr(catWalkSpeed));
    npc->GetAttrList().SetAttrA(npc, catRunSpeed, owner->GetAttr(catRunSpeed));
    npc->SetCanRun(TRUE);npc->SetAlwaysRun(TRUE);
    // Child choice is a documented reconstruction from original event names,
    // not a recovered AI row. No damage/attack attributes are injected here.
    const int attacks[4] = {32035, 32034, 32035, 32035};
    const int now = CGameWorld::GetInstance().GetGameFrame();
    states[npc->GetObjID()] = {npc, owner, scene, owner->GetObjID(),
        now + CONVERT_TIME(policy.lifetimeMs), now, attacks[rune], rune, false, false, 0, 0, 0};
    // Supply the host immediately after the appear event. Later observers
    // use the usual pet query, without changing pet slots or lifetime.
    CCliMessageHandler::GetInstance().DoSyncPetData(owner,npc,0);
    INF("sorcerer_summon spawn owner=%u npc=%u template=%d rune=%d attack=%d lifetime_ms=%d schedule_ms=%d passive=%d count=%d",
        owner->GetObjID(), npc->GetObjID(), 2486 + rune, rune, attacks[rune], policy.lifetimeMs, ScheduleMs, passive, count + 1);
    return mrcTrue;
}

void Explode(State& state) {
    CNpc* npc = state.npc;
    CSpell* original = npc->GetSpellBook().GetMainSpell(32033);
    if (!original || !npc->GetRegion()) return;
    const RunePolicy& policy = Policies()[3];
    CSpellCopy spell;
    original->CopyTo(&spell);
    spell.SetAttr(satRangeType, sprtCircle);
    // Scanner range parameters are centimetres; configuration is in grids.
    spell.SetAttr(satRangeParam1, policy.explosionGrids * (GRID_WIDTH / POINT_PER_CM));
    spell.SetAttr(satRangeParam2, 0);
    spell.SetAttr(satSpeed, 0);
    spell.SetAttr(satMaxTargetCount, policy.explosionTargets);
    CSpellInstance inst;
    if (!inst.Init(&spell, npc, npc->GetObjID(), CGameWorld::GetInstance().GetGameFrame(),
                  state.impactX, state.impactY, state.impactZ)) return;
    auto& scan = inst.GetScanner();
    if (!scan.Init(npc, &spell, npc->GetFaceDirection())) return;
    scan.SetCenterPt(state.impactX, state.impactY, state.impactZ);
    scan.SetTargetPt(state.impactX, state.impactY, state.impactZ);
    scan.Scan(npc->GetRegion(), npc);
    scan.BeginTarget();
    int count = 0;
    while (TARGET_NODE* node = scan.NextTarget()) {
        CCharacter* target = CGameWorld::GetInstance().FindValidCharacter(node->dwTargetID);
        if (!target || target == npc || target == state.owner || target->IsDead() ||
            target->GetScene() != state.scene || !state.owner->CanAttack(target)) continue;
        if (scan.DoSingleBullet(&inst, npc, target, npc, betDamage, FALSE)) ++count;
        if (count >= policy.explosionTargets) break;
    }
    INF("sorcerer_summon explosion owner=%u npc=%u targets=%d spell=32033", state.ownerId, npc->GetObjID(), count);
}
}

int Summon(CCharacter* caster) {
    if (!caster || caster->GetObjType() != otRole) return mrcError;
    CSpellInstance* pending = caster->GetPendingSpell();
    if (!pending || pending->GetID() != 3203) return mrcFalse;
    return Spawn(static_cast<CRole*>(caster), pending->GetRuneSlot(), pending->GetLevel(), false);
}

void OnKill(CRole* owner, CCharacter* victim) {
    if (!owner || !victim || victim == owner || !Equipped(owner) ||
        owner->GetState() != rsPlaying || owner->IsLoading() || owner->IsDead() ||
        owner->GetScene() != victim->GetScene() || !victim->IsDead()) return;
    // Never turn pets, summoned children or owner-bound fixtures into souls.
    if (victim->GetHostID() || (victim->GetObjType() == otNpc && static_cast<CNpc*>(victim)->IsSummoned())) return;
    CSpellSet* set = owner->GetSpellBook().GetSpellSet(3203);
    // IsEnabled is a dormant legacy flag (normal learned sets leave it false).
    // Use the same learned-set/template contract as GetMainSpell instead.
    if (!set || set->GetLevel() < 0 || !set->GetSpell()) return;
    int rune = set->GetRuneSlot();
    if (rune < 0 || rune > 3) return;
    const int now = CGameWorld::GetInstance().GetGameFrame();
    auto& admission = owners[owner->GetObjID()];
    if (admission.owner != owner) admission = {owner, 0, 0, 0};
    if (admission.lastVictim == victim->GetObjID() && admission.lastFrame == now) return;
    admission.lastVictim = victim->GetObjID(); admission.lastFrame = now;
    const RunePolicy& policy = Policies()[rune];
    const int cooldownKey = MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER, 3203);
    if (now < admission.ready || !owner->GetCoolDown().CheckReady(cooldownKey)) {
        INF("sorcerer_summon passive_wait owner=%u rune=%d", owner->GetObjID(), rune);
        return;
    }
    const int roll = g_Random(0, 10000);
    Prune();
    int count = 0;
    for (const auto& entry : states)
        if (entry.second.owner == owner && entry.second.ownerId == owner->GetObjID()) ++count;
    if (!PassiveAllowed(true, count, now, admission.ready, policy.chance, roll)) {
        if (count >= MaximumSouls)
            INF("sorcerer_summon cap owner=%u count=%d passive=1", owner->GetObjID(), count);
        return;
    }
    // Passive spawning does not use the active cast path: no active cooldown,
    // mana debit, movement/action cancellation or client packet is invented.
    if (Spawn(owner, rune, set->GetLevel(), true) == mrcTrue) {
        admission.ready = now + CONVERT_TIME(policy.passiveIntervalMs);
        // Native role cooldowns already survive save/reentry and GS travel.
        // Use the event namespace, leaving active spell/group cooldowns intact.
        if (policy.passiveIntervalMs > 0) {
            INT32 interval = CONVERT_TIME(policy.passiveIntervalMs);
            owner->AddCooldown(cooldownKey, interval);
        }
    }
}

void OnDamage(CBullet* bullet, CCharacter* target) {
    if (!bullet || !target || bullet->GetTargetHpChangeValue() >= 0) return;
    auto it = states.find(bullet->GetCasterID());
    if(it!=states.end()&&bullet->GetSpellID()==it->second.attack&&ValidNpc(it->first,it->second)&&ValidOwner(it->second))
        cqyh::strengthen::SoulHit(it->second.owner,-bullet->GetTargetHpChangeValue());
    if (it == states.end() || it->second.rune != 3 || it->second.exploding ||
        bullet->GetSpellID() != it->second.attack || !ValidNpc(it->first, it->second) ||
        !ValidOwner(it->second)) return;
    // Defer until the original bullet has finished. The child explosion cannot
    // recurse into itself and the caster remains alive while its bullets run.
    it->second.exploding = true;
    it->second.impactX = target->GetX();
    it->second.impactY = target->GetY();
    it->second.impactZ = target->GetZ();
}

void Unequip(CRole* owner) {
    if (!owner) return;
    for (auto it = states.begin(); it != states.end();) {
        if (it->second.owner != owner) { ++it; continue; }
        if (ValidNpc(it->first, it->second)) it->second.npc->DeleteSelf();
        it = states.erase(it);
    }
    // Keep the admission timer: removing/rebinding a shortcut cannot bypass it.
}

void ForgetOwner(CRole* owner) {
    Unequip(owner);
    if (owner) owners.erase(owner->GetObjID());
}

bool Tick(CNpc* npc) {
    if (!npc) return true;
    auto it = states.find(npc->GetObjID());
    if (it == states.end() || it->second.npc != npc) return true;
    State state = it->second;
    const int now = CGameWorld::GetInstance().GetGameFrame();
    if (!ValidNpc(it->first, state) || !ValidOwner(state) || npc->IsDead() || now >= state.expires) {
        states.erase(it);
        npc->DeleteSelf(); // disappear without death rewards or a new corpse
        return false;
    }
    if (state.exploding) {
        if (!state.exploded) {
            it->second.exploded = true;
            it->second.expires = now + CONVERT_TIME(1000);
            Explode(it->second);
        }
        return true;
    }
    if (now < state.nextAction) return true;
    it->second.nextAction = now + CONVERT_TIME(ScheduleMs);
    CSpell* attack = npc->GetSpellBook().GetMainSpell(state.attack);
    if (!npc->GetRegion()) return true;
    static int traceBudget = 16;
    if (traceBudget-- > 0)
        INF("sorcerer_summon tick npc=%u owner=%u spell=%d available=%d x=%lld y=%lld ownerx=%lld ownery=%lld canmove=%d walk=%d run=%d",
            npc->GetObjID(), state.ownerId, state.attack, attack != NULL,
            npc->GetX(), npc->GetY(), state.owner->GetX(), state.owner->GetY(),
            npc->CanActiveMove(), npc->GetAttr(catWalkSpeed), npc->GetAttr(catRunSpeed));
    // Skeleton-style order: owner's real recent victim, retained valid enemy,
    // then a bounded nearby wild-monster scan. Never proactively scan players.
    auto valid=[&](CCharacter* target)->bool {
        return attack&&target&&target!=npc&&target!=state.owner&&!target->IsDead()
            &&target->GetHostID()!=state.ownerId&&target->GetScene()==state.scene&&state.owner->CanAttack(target)
            &&npc->CheckTarget(target,attack->GetAttr(satTargetObjType),attack->GetAttr(satTargetRelationship),
                attack->GetAttr(satTargetStance),attack->GetAttr(satTargetDeadLimit),attack->GetAttr(satTargetCheckNode))==errSuccess
            &&g_Abs(target->GetX()-state.owner->GetX())<=AcquisitionGrids*GRID_WIDTH
            &&g_Abs(target->GetY()-state.owner->GetY())<=AcquisitionGrids*GRID_WIDTH;
    };
    if(state.owner->GetPetState()==psIdle) {
        it->second.target=0;
        if(!npc->IsCasting()&&npc->CanActiveMove()&&npc->GetMoveState()!=CMS_STAND)npc->Stand(FALSE);
        return true;
    }
    CCharacter* target=nullptr;
    if(state.owner->GetLastTargetTimer()+TARGET_WASHOUT_TIME>=CGameWorld::GetInstance().GetGameTime())
        target=CGameWorld::GetInstance().FindValidCharacter(state.owner->GetLastTargetID());
    if(!valid(target))target=CGameWorld::GetInstance().FindValidCharacter(state.target);
    if(!valid(target))target=nullptr;
    if(!target&&attack&&now>=state.nextScan) {
        it->second.nextScan=now+CONVERT_TIME(ScanMs);
        INT64 nearest=static_cast<INT64>(ProactiveGrids*GRID_WIDTH)*ProactiveGrids*GRID_WIDTH;
        auto visit=[&](CNpc* candidate)->BOOL {
            if(!candidate||candidate->GetHostID()||candidate->IsDeleteSelf()||!valid(candidate))return TRUE;
            const INT64 dx=candidate->GetX()-npc->GetX(),dy=candidate->GetY()-npc->GetY();
            const INT64 distance=dx*dx+dy*dy;
            if(distance<nearest){nearest=distance;target=candidate;}
            return TRUE;
        };
        auto region=[&](CRegion* r)->BOOL{return r->TraverseNpc(visit);};npc->GetRegion()->Traverse9Region(region);
    }
    it->second.target=target?target->GetObjID():0;
    if(npc->IsCasting()||npc->GetPendingSpell())return true;
    if(target) {
        const int result=npc->CastSpell(attack,target,target->GetX(),target->GetY(),target->GetZ());
        if((result==errSpellOutOfRange||result==errSpellObstacled)&&npc->CanActiveMove()&&now>=state.nextMove) {
            const bool moving=npc->GetMoveState()==CMS_RUN||npc->GetMoveState()==CMS_WALK||npc->GetMoveState()==CMS_MOVE;
            if(!moving||target->GetX()/GRID_WIDTH!=state.moveX/GRID_WIDTH||target->GetY()/GRID_WIDTH!=state.moveY/GRID_WIDTH)
                npc->MoveTo(target->GetX(),target->GetY());
            it->second.moveX=target->GetX();it->second.moveY=target->GetY();it->second.nextMove=now+CONVERT_TIME(500);
        }
    } else if(g_Abs(npc->GetX()-state.owner->GetX())>FollowGrids*GRID_WIDTH||g_Abs(npc->GetY()-state.owner->GetY())>FollowGrids*GRID_WIDTH) {
        if(g_Abs(npc->GetX()-state.owner->GetX())>AcquisitionGrids*GRID_WIDTH||g_Abs(npc->GetY()-state.owner->GetY())>AcquisitionGrids*GRID_WIDTH) {
            if(npc->GetAIProcessor())npc->GetAIProcessor()->JumpToHost();
        } else if(npc->CanActiveMove()&&now>=state.nextMove) {
            const bool moving=npc->GetMoveState()==CMS_RUN||npc->GetMoveState()==CMS_WALK||npc->GetMoveState()==CMS_MOVE;
            if(!moving||state.owner->GetX()/GRID_WIDTH!=state.moveX/GRID_WIDTH||state.owner->GetY()/GRID_WIDTH!=state.moveY/GRID_WIDTH)
                npc->MoveTo(state.owner->GetX(),state.owner->GetY());
            it->second.moveX=state.owner->GetX();it->second.moveY=state.owner->GetY();it->second.nextMove=now+CONVERT_TIME(500);
        }
    }
    return true;
}
void Forget(CNpc* npc) {
    if (!npc) return;
    auto it = states.find(npc->GetObjID());
    if (it != states.end() && it->second.npc == npc) states.erase(it);
}
namespace {
INT32 Invoke264(void* target, BOOL rollback, INT32, INT32, INT32, void*) {
    return rollback ? mrcError : Summon(static_cast<CCharacter*>(target));
}
}
ModifierFunc* Modifier264() {
    static ModifierFunc function = {Invoke264, FALSE};
    return &function;
}
} }
