#pragma once
#include "TargetProfile.h"

namespace ws::visual {
inline constexpr Signature kNormalSpellSignatures[] = {
    {"PrimaryAbilityWrapper", 0x11c2810, 15, {0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x83,0x79,0x08,0x00,0x48,0x8b,0xd9,0x74}},
    {"LeftMouseCommand", 0x11a5f40, 14, {0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x56,0x57,0x41,0x54}},
    {"LeftMousePrimaryCall", 0x11a60a6, 5, {0xe8,0x85,0x80,0x01,0x00}},
    {"MainPlayerGetter", 0x10f8d30, 16, {0x48,0x8b,0x89,0xc8,0x07,0x00,0x00,0x48,0x85,0xc9,0x74,0x0c,0x48,0x8b,0x89,0x48}},
    {"MySkillManager", 0xba0240, 15, {0x40,0x53,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff}},
    {"FindLearnedSpell", 0x111e970, 15, {0x40,0x57,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff}}
    ,{"InPrimaryAbility",0x11c0c60,16,{0x81,0xfa,0x47,0x06,0,0,0x7f,0x53,0x74,0x30,0x81,0xfa,0xab,0x05,0,0}}
    ,{"TargetLookup",0x11060f0,12,{0x48,0x83,0xec,0x28,0xe8,0x17,0xcf,0xff,0xff,0x48,0x8b,0xc8}}
    ,{"LeftMouseTraceArgument",0x11a6170,10,{0x4c,0x8b,0x87,0x14,0x09,0,0,0x45,0x33,0xc9}}
    ,{"CastTraceActor",0xba0440,14,{0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x48,0x85,0xc9,0x74,0x4a}}
    ,{"FSMIOGetter",0xba6cc0,14,{0x48,0x83,0xec,0x28,0x8b,0x05,0x26,0x17,0x4c,0x02,0xa8,0x01,0x75,0x23}}
    ,{"ClearDesireAbility",0x11be830,15,{0x40,0x57,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff}}
    ,{"SetDesireActor",0x11be4a0,13,{0x40,0x55,0x41,0x54,0x41,0x55,0x48,0x8b,0xec,0x48,0x83,0xec,0x50}}
    ,{"InputShiftStore",0x11bf93b,9,{0x0b,0x0d,0x13,0x09,0x0f,0x02,0x89,0x4b,0x08}}
    ,{"AttackabilityPredicate",0x111fee0,15,{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18}}
    ,{"PhysicalKeyQuery",0x10f6af0,6,{0x40,0x53,0x48,0x83,0xec,0x20}}
    ,{"TargetUpdate",0x11c0560,12,{0x48,0x8b,0xc4,0x55,0x41,0x54,0x41,0x55,0x48,0x8d,0x68,0xa1}}
    ,{"TargetDeathInterface",0x11c0724,15,{0x48,0x81,0xc1,0x68,0x05,0,0,0x48,0x8b,0x01,0xff,0x50,0x10,0x85,0xc0}}
};
// Shipping IMMOActor actor types: 3 other player, 4 functional NPC,
// 5 monster, 6 boss. Relation comes from the same native predicate as SetDesireActor.
inline bool AllowNormalPress(bool physicalShift,bool immuneShift,bool controller,bool trace,
    bool castActor,bool live,bool self,int actorType,bool attackable){
    if(!controller)return false;
    if(!trace||!castActor)return physicalShift; // immune-Shift never casts into ground
    if(!live||self)return false;
    if(actorType==4&&!attackable)return false; // friendly services stay interactive even with Shift
    if(actorType==3)return (physicalShift||immuneShift)&&(attackable||physicalShift);
    return physicalShift||attackable;
}
inline bool CancelOwnedNormal(bool class6,bool sameLearned,bool ordinaryBlank,bool deadOrRemoved){
    return class6&&sameLearned&&(ordinaryBlank||deadOrRemoved);
}
inline bool AllowNormalPressTarget(bool controller,bool currentTrace,bool castActor,bool liveSameActor,bool ownerIsTarget){
    return controller&&currentTrace&&castActor&&liveSameActor&&!ownerIsTarget;
}
inline bool KeepTargetedNormalOnRelease(bool original,int spell,bool paired,bool class6,bool sameLearned,
    bool liveAttackTarget,std::uint32_t abilityFlags,std::uintptr_t returnRva){
    if(original)return true;
    const bool releaseSite=returnRva==0x11abc8d||returnRva==0x11abcb7||returnRva==0x11abccf;
    // Actual release has target-preserving ClearDesireTarget first. Only prevent
    // its second, non-primary cleanup for the same approved normal attack.
    // 0x08 is explicit cancel-on-release; preserve it. 0x10/0x40 are the exact
    // original caller prerequisites before its InPrimaryAbility classification.
    return releaseSite&&(spell==3000||spell==3200||spell==3201||spell==3217)&&paired&&class6&&sameLearned&&liveAttackTarget
        &&(abilityFlags&0x58u)==0x50u;
}
// A primary-ability query also runs while clearing/resetting desired abilities.
// Only the proven real mouse-press command callsite may obtain the fallback.
// Native command processing still owns Shift/immune-Shift/target/AI semantics.
inline bool AllowNormalSpellFallback(bool insideMouseCommand, std::uintptr_t returnRva) {
    return insideMouseCommand && returnRva == 0x11a60ab;
}
// Typed accessors are supplied by the pinned runtime adapter or isolated mocks.
// No allocation, class mutation, skill construction, network send or skill-table edit.
struct NormalSpellAccess {
    void* (*owner)(void* selector);
    int (*classId)(void* actor);
    void* (*learned)(int spellId);
    bool (*usable)(void* ability, void* actor);
};
inline void* LearnedSorcererPrimary(const NormalSpellAccess& access) {
    if(!access.learned)return nullptr;
    for(int id : {3201,3217,3200})if(auto ability=access.learned(id))return ability;
    return nullptr;
}
inline void* ResolveSorcererNormalSpell(void* original, void* selector, const NormalSpellAccess& access, bool forceMelee=false) {
    if (original) return original;
    if (!selector || !access.owner || !access.classId || !access.learned || !access.usable) return nullptr;
    auto actor = access.owner(selector);
    if (!actor) return nullptr;
    const int cls=access.classId(actor);
    if(cls!=4&&cls!=6)return nullptr;
    // Taoist uses its learned melee attack; never substitute a ranged spell.
    auto learned = cls==4 ? access.learned(3000) : (forceMelee ? access.learned(3200) : LearnedSorcererPrimary(access));
    if (!learned || !access.usable(learned, actor)) return nullptr;
    return learned;
}
// A release must identify the same ability that this fallback provided on press.
// No new cast authorization is granted on release, so mana/usability must NOT
// prevent cancellation after the preceding attack spent its mana.
struct NormalSpellReleaseState { void* controller{};void* owner{};void* ability{}; };
inline void* ResolveSorcererNormalInput(void* original,void* selector,const NormalSpellAccess& access,
    void* controller,bool release,NormalSpellReleaseState& armed,bool forceMelee=false){
    if(original)return original;
    if(!release){
        armed={};
        auto ability=ResolveSorcererNormalSpell(nullptr,selector,access,forceMelee);
        if(ability)armed={controller,access.owner(selector),ability};
        return ability;
    }
    if(!controller||armed.controller!=controller||!selector||!access.owner||!access.classId||!access.learned){armed={};return nullptr;}
    auto owner=access.owner(selector);
    if(!owner||owner!=armed.owner||(access.classId(owner)!=6&&access.classId(owner)!=4)){armed={};return nullptr;}
    // Resolve current learned state instead of dereferencing a saved UObject
    // across scene transitions; require exact identity with our matching press.
    for(int id : {3000,3201,3217,3200}){
        if((access.classId(owner)==4)!=(id==3000))continue;
        auto learned=access.learned(id);
        if(learned&&learned==armed.ability)return learned;
    }
    armed={};return nullptr;
}
}
