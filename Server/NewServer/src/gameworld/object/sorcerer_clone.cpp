#include "stdafx.h"
#include "sorcerer_clone.h"
#include "sorcerer_clone_policy.h"
#include "role.h"
#include "hero.h"
#include "npc.h"
#include "scene.h"
#include "game_world.h"
#include "spell_instance.h"
#include "spell_config.h"
#include "spell_set.h"
#include "spell_book_npc.h"
#include "aura.h"
#include "target_scanner.h"
#include "item_bag.h"
#include "item.h"
#include "message_handler.h"
#include <array>
#include "g2c_message.h"
#include <map>
#include <vector>
#include <memory>

namespace cqyh { namespace sorcerer_clone {
namespace {
class SnapshotBook : public CNpcSpellBook {
public:
    std::map<int,CSpellCopy> spells;
    CSpell* GetMainSpell(INT32 id) override {
        auto i=spells.find(id);return i==spells.end()?NULL:&i->second;
    }
    CAura* GetAura(INT32 id) override { return CSpellConfig::GetInstance().FindAuraTemplate(id); }
};
struct State {
    CHero* actor{};CRole* owner{};UINT32 ownerId{};
    int expires{},nextDecision{},deadUntil{},rune{},weaponType{},lifetimeMs{},damageRate{};
    unsigned rotation{};
    SnapshotBook book;
    std::vector<ItemInfo> equipment;
    std::array<UINT16,NES_TOTAL> refineLevels{};
    std::vector<int> attacks;
    ExternalMessage::G2C_SYNC_ROLE_DATA appearance{};
};
// Engine destructors can call this module during global shutdown.
auto& states=*new std::map<UINT32,std::unique_ptr<State>>;
UINT32 generator=0;
State* Find(CHero* actor) {
    if(!actor)return NULL;auto i=states.find(actor->GetObjID());
    return i!=states.end()&&i->second->actor==actor?i->second.get():NULL;
}
bool OwnerValid(const State& s) {
    auto current=CGameWorld::GetInstance().FindRole(s.ownerId);
    if(!current||current!=s.owner)return false;
    const auto status=current->GetState();
    return (status==rsPlaying||status==rsInJump||status==rsJumpInGSWaitClientLoad||status==rsWaitClientLoad)
        &&!current->IsDead();
}
bool Place(State& s,CScene* scene,INT64 x,INT64 y,INT64 z) {
    for(int n=0;n<8;++n) {
        const ZONE_DATA* zone=NULL;const GRID_DATA* grid=NULL;
        const auto px=x+g_nAdjacentX[n]*GRID_WIDTH,py=y+g_nAdjacentY[n]*GRID_WIDTH;
        if(!scene->GetLowerGrid(px,py,z+GRID_WIDTH,zone,grid)||!grid||grid->bBlockMove||grid->bOutOfPoly)continue;
        s.actor->SetX(px);s.actor->SetY(py);s.actor->SetZ(grid->uHighLayer*GRID_LAYER_HEIGHT);
        s.actor->SetFaceDirection(s.owner->GetFaceDirection());
        if(scene->AddHero(s.actor,soatSpawn)) {
            // Phantoms never ride. Clear reused client actor/preview mount state.
            CCliMessageHandler::GetInstance().DoCharOffMount(s.actor);
            // Hero IDs need the hero master record even when the client
            // reuses a cached actor and does not send an appearance query.
            if(s.owner->GetScene()==scene && !s.owner->IsLoading())
                CCliMessageHandler::GetInstance().DoSyncHeroData(s.owner,s.actor,0);
            return true;
        }
    }
    return false;
}
void EraseParked(UINT32 id) {
    auto i=states.find(id);if(i==states.end())return;
    auto actor=i->second->actor;
    actor->UnInit(); // Forget erases the state after native spell cleanup.
    CGameWorld::GetInstance().DelHero(actor);
}
bool TargetValid(State& s,CCharacter* target,CSpell* spell) {
    return target&&target!=s.actor&&target!=s.owner&&!target->IsDead()
        &&target->GetHostID()!=s.ownerId&&target->GetScene()==s.actor->GetScene()&&s.owner->CanAttack(target)
        &&g_Abs(target->GetX()-s.owner->GetX())<=20*GRID_WIDTH
        &&g_Abs(target->GetY()-s.owner->GetY())<=20*GRID_WIDTH
        &&s.actor->CheckTarget(target,spell->GetAttr(satTargetObjType),spell->GetAttr(satTargetRelationship),
            spell->GetAttr(satTargetStance),spell->GetAttr(satTargetDeadLimit),spell->GetAttr(satTargetCheckNode))==errSuccess;
}
CCharacter* Target(State& s,CSpell* spell) {
    auto& world=CGameWorld::GetInstance();
    auto target=world.FindValidCharacter(s.owner->GetLastTargetID());
    if(s.owner->GetLastTargetTimer()+TARGET_WASHOUT_TIME>=world.GetGameTime()
        &&TargetValid(s,target,spell))return target;
    // Autonomous acquisition is restricted to hostile, unowned NPCs.
    // Player combat follows the owner's explicit, legal target instead.
    CTargetScanner scanner;
    if(!scanner.Init(s.actor,sprtCircle,12*(GRID_WIDTH/POINT_PER_CM),0,0,
        s.actor->GetFaceDirection(),1<<otNpc,spell->GetAttr(satTargetRelationship),
        spell->GetAttr(satTargetStance),FALSE,FALSE,FALSE,spell->GetAttr(satTargetCheckNode)))return NULL;
    scanner.SetCenterPt(s.actor->GetX(),s.actor->GetY(),s.actor->GetZ());
    scanner.SetTargetPt(s.actor->GetX(),s.actor->GetY(),s.actor->GetZ());
    if(!scanner.Scan(s.actor->GetRegion(),s.actor))return NULL;
    scanner.BeginTarget();
    while(auto node=scanner.NextTarget()) {
        target=world.FindValidCharacter(node->dwTargetID);
        if(target&&!target->GetHostID()&&TargetValid(s,target,spell))return target;
    }
    return NULL;
}
}
ISpellBook* Book(CHero* actor) { auto s=Find(actor);return s?&s->book:NULL; }
bool DamageAllowed(CCharacter* caster,CCharacter* target) {
    if(!caster||caster->GetObjType()!=otHero)return true;
    auto actor=static_cast<CHero*>(caster);
    if(!actor->IsPhantom())return true;
    auto s=Find(actor);
    // Allegiance is live owner state, never the appearance/stat snapshot.
    // Recheck delayed hits as well as acquisition: PK mode, team and guild
    // may change after a projectile has already been launched.
    return s&&OwnerValid(*s)&&target&&target!=s->owner&&target!=actor
        &&s->owner->CanAttack(target)&&actor->CanAttack(target);
}
int WeaponType(CHero* actor) { auto s=Find(actor);return s?s->weaponType:WEAPONTYPE_HAND; }
bool Appearance(CHero* actor,ExternalMessage::G2C_SYNC_ROLE_DATA& data) {
    auto s=Find(actor);if(!s)return false;data=s->appearance;
    data.nMaxHp=actor->GetAttr(catMaxHp);data.nMaxMp=actor->GetAttr(catMaxMp);return true;
}
bool Equipment(CHero* actor,std::vector<ItemInfo>& items,std::vector<std::uint16_t>& levels) {
    auto s=Find(actor);if(!s||!OwnerValid(*s))return false;
    items=s->equipment;levels.assign(s->refineLevels.begin(),s->refineLevels.end());return true;
}
void Forget(CHero* actor) {
    if(!actor)return;auto i=states.find(actor->GetObjID());
    if(i!=states.end()&&i->second->actor==actor)states.erase(i);
}
void ForgetOwner(CRole* owner) {
    std::vector<UINT32> parked;
    for(auto& pair:states)if(pair.second->owner==owner&&pair.second->ownerId==owner->GetObjID()) {
        if(pair.second->actor->GetScene())pair.second->actor->DeleteSelf();
        else parked.push_back(pair.first);
    }
    for(auto id:parked)EraseParked(id);
}
void OwnerFrame(CRole* owner) {
    if(!owner)return;
    std::vector<UINT32> parked;
    const auto now=CGameWorld::GetInstance().GetGameFrame();
    for(auto& pair:states) {
        State& s=*pair.second;if(s.owner!=owner||s.ownerId!=owner->GetObjID())continue;
        auto actor=s.actor;
        if(!OwnerValid(s)||actor->IsDeleteSelf()) {
            if(actor->GetScene())actor->DeleteSelf();else parked.push_back(pair.first);
            continue;
        }
        // Hold the existing entity during loading, preserving HP, spell
        // snapshots, independent cooldowns and the ORIGINAL expiration frame.
        auto destination=owner->IsLoading()||owner->GetState()!=rsPlaying?NULL:owner->GetScene();
        if(actor->GetScene()!=destination) {
            if(actor->GetScene()) {
                if(actor->IsCasting())actor->BreakCast(FALSE,FALSE);
                actor->Stand(TRUE);
                actor->GetScene()->RemoveHero(actor);
            }
            if(now>=s.expires||actor->IsDead()){parked.push_back(pair.first);continue;}
            if(destination&&Place(s,destination,owner->GetX(),owner->GetY(),owner->GetZ()))
                INF("sorcerer_clone follow-map owner=%u clone=%u scene=%d remaining_ms=%d",
                    s.ownerId,pair.first,destination->GetSceneTempID(),(s.expires-now)*1000/GAME_FPS);
        } else if(!destination&&now>=s.expires)parked.push_back(pair.first);
    }
    for(auto id:parked)EraseParked(id);
}
bool Summon(CCharacter* caster,CSpellInstance* spell) {
    if(!caster||caster->GetObjType()!=otRole||!spell||spell->GetID()!=Skill)return false;
    auto owner=static_cast<CRole*>(caster);const auto rune=spell->GetRuneSlot();
    if(owner->GetClass()!=clsSorcerer||!ValidRune(rune)||owner->IsDead()||owner->IsLoading()||!owner->GetScene())return false;
    const int lifetimeSeconds=spell->GetExParam()->m_nX[1],damageDelta=spell->GetExParam()->m_nX[3];
    if(!ValidParameters(lifetimeSeconds,damageDelta)) {
        WRN("sorcerer_clone rejected invalid native parameters seconds=%d damage_delta=%d",lifetimeSeconds,damageDelta);return false;
    }
    auto& world=CGameWorld::GetInstance();
    UINT32 id=0;CHero* actor=NULL;
    for(unsigned attempt=0;attempt<1024&&!actor;++attempt) {
        id=MakeObjectID(otHero,0x0e000000u|(++generator&0x00ffffffu));
        if(!world.FindHero(id))actor=world.NewHero(id);
    }
    if(!actor)return false;
    if(!actor->InitPhantom(owner,id)){actor->UnInit();world.DelHero(actor);return false;}
    auto state=std::make_unique<State>();auto& s=*state;s.actor=actor;s.owner=owner;s.ownerId=owner->GetObjID();s.rune=rune;s.weaponType=owner->GetWeaponType();
    s.lifetimeMs=lifetimeSeconds*1000;s.damageRate=10000+damageDelta;
    s.expires=world.GetGameFrame()+CONVERT_TIME(s.lifetimeMs);
    owner->GetSpellBook().BeginSpellSet();
    while(auto set=owner->GetSpellBook().NextSpellSet())if(auto learned=set->GetSpell()) {
        learned->CopyTo(&s.book.spells[set->GetID()]);
        if(set->GetID()>=3200&&set->GetID()<3300
            &&learned->GetAttr(satCastType)==spctActive&&learned->GetAttr(satAttackType)>0
            &&set->GetID()!=Skill&&set->GetID()!=3203)s.attacks.push_back(set->GetID());
    }
    auto& d=s.appearance;d.wMsg=ExternalMessage::g2c_sync_role_data;d.dwRoleID=id;
    strxcpy(d.szName,owner->GetName(),sizeof(d.szName));d.byClass=owner->GetClass();d.bySex=owner->GetSex();
    d.byHairType=owner->GetHairType();d.byHairColor=owner->GetHairColor();d.byFaceType=owner->GetFaceType();d.bySkinColor=owner->GetSkinColor();
    d.byFaction=owner->GetFaction();d.dwPkValue=owner->GetPkValue();d.byPkMode=owner->GetPkMode();d.dwTeamID=owner->GetTeamID();d.dwGuildID=owner->GetGuildID();
    d.byRefineFx=owner->GetItemBag()->GetRefineFx();owner->GetItemBag()->GetAppearance(d.anAvatar);
    // Inspection is a read-only summon-time snapshot, never the owner's hero bag.
    owner->GetItemBag()->GetRefineLevels(s.refineLevels.data());
    owner->GetItemBag()->Begin();
    while (const Item* item=owner->GetItemBag()->Next())
        if(item->m_iteminfo.m_byConSlot==CONSLOT_EQUIPPED ||
           (item->m_iteminfo.m_byConSlot==CONSLOT_RECOVER && item->m_iteminfo.m_byItemSlot==0))
            s.equipment.push_back(item->m_iteminfo);

    actor->GetAttrList().SetAttrBase(actor,catDmgEnhance,SnapshotDamageEnhance(owner->GetAttr(catDmgEnhance),damageDelta));
    // Recasting replaces this owner's previous illusion; no recursive clones
    // and no slot in the owner's real hero/equipment/durability state is used.
    ForgetOwner(owner);states[id]=std::move(state);
    if(!Place(*states[id],owner->GetScene(),owner->GetX(),owner->GetY(),owner->GetZ())) {
        EraseParked(id);return false;
    }
    // Use the validated smart-position destination and native teleport checks.
    const auto x=spell->GetScanner().GetTargetX(),y=spell->GetScanner().GetTargetY(),z=spell->GetScanner().GetTargetZ();
    if(x!=owner->GetX()||y!=owner->GetY())owner->JumpTo(x,y,z,owner->GetFaceDirection());
    INF("sorcerer_clone spawn owner=%u clone=%u rune=%d lifetime_ms=%d damage_rate=%d skills=%u",
        owner->GetObjID(),id,rune,states[id]->lifetimeMs,states[id]->damageRate,unsigned(states[id]->book.spells.size()));
    return true;
}
bool Tick(CHero* actor) {
    auto s=Find(actor);if(!s)return true;
    const auto now=CGameWorld::GetInstance().GetGameFrame();
    if(!OwnerValid(*s)||actor->IsDeleteSelf()){actor->DeleteSelf();return true;}
    if(actor->IsDead()||now>=s->expires) {
        if(!actor->IsDead())actor->Die(0);
        if(!s->deadUntil)s->deadUntil=now+CONVERT_TIME(500);
        if(now>=s->deadUntil)actor->DeleteSelf();
        return true;
    }
    if(s->owner->IsLoading()||actor->GetScene()!=s->owner->GetScene())return true;
    if(auto casting=actor->GetCastingSpell()) {
        if(casting->GetAttr(satAttackType)>0) {
            auto target=CGameWorld::GetInstance().FindValidCharacter(casting->GetScanner().GetLockedTarget());
            if(target&&!DamageAllowed(actor,target))actor->BreakCast(FALSE,FALSE);
        }
        return true;
    }
    if(now<s->nextDecision)return true;
    s->nextDecision=now+g_Max(1,CONVERT_TIME(100));
    CCharacter* target=NULL;bool approach=false;
    for(unsigned n=0;n<s->attacks.size();++n) {
        const auto index=(s->rotation+n)%s->attacks.size();
        auto attack=s->book.GetMainSpell(s->attacks[index]);if(!attack)continue;
        if(!target)target=Target(*s,attack);
        if(!TargetValid(*s,target,attack))continue;
        const auto result=actor->CastSpell(attack,target,target->GetX(),target->GetY(),target->GetZ());
        if(result==errSuccess){s->rotation=(index+1)%s->attacks.size();return true;}
        if(result==errSpellOutOfRange)approach=true;
    }
    if(approach&&target){actor->MoveTo(target->GetX(),target->GetY());return true;}
    if(g_Abs(actor->GetX()-s->owner->GetX())>2*GRID_WIDTH||g_Abs(actor->GetY()-s->owner->GetY())>2*GRID_WIDTH) {
        if(g_Abs(actor->GetX()-s->owner->GetX())>20*GRID_WIDTH||g_Abs(actor->GetY()-s->owner->GetY())>20*GRID_WIDTH)
            actor->JumpTo(s->owner->GetX(),s->owner->GetY(),s->owner->GetZ(),s->owner->GetFaceDirection());
        else actor->MoveTo(s->owner->GetX(),s->owner->GetY());
    }
    return true;
}
} }
