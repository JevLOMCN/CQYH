#include "stdafx.h"
#include "ws_dragon_smoke.h"
#include "ws_dragon_runtime.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "missile.h"
#include "spell.h"
#include "spell_config.h"
#include "target_scanner.h"
#include "game_world.h"
#include <algorithm>
#include <array>
#include <map>
#include <cstring>

namespace cqyh { namespace dragon { namespace {
struct Field {CMissile* actor{};unsigned id{};};
struct Owned {
    CRole* actor{};unsigned session{};unsigned next{};
    std::map<unsigned,Field> fields;
    std::map<unsigned,CNpc*> members;
};
struct TargetState {
    CNpc* actor{};unsigned id{};int templateID{},applied{};
    std::map<unsigned,int> contributors;
};
auto& owners=*new std::map<unsigned,Owned>();
auto& targets=*new std::map<unsigned,TargetState>();
constexpr std::array<int,10> AttackAttrs={catPhyAtk,catMaxPhyAtk,catMagAtk,catMaxMagAtk,catTaoAtk,catMaxTaoAtk,catStabAtk,catMaxStabAtk,catArcheryAtk,catMaxArcheryAtk};
unsigned Now(){return CGameWorld::GetInstance().GetGameFrame();}
bool Evidence(CRole* role){return role&&std::strncmp(role->GetUserName(),"wsflow_",7)==0;}
bool OwnerValid(unsigned id,const Owned& state){return state.actor&&CGameWorld::GetInstance().FindRole(id)==state.actor&&state.actor->GetSessionID()==state.session&&!state.actor->IsLoading()&&!state.actor->IsDead()&&!state.actor->IsDeleteSelf();}
bool TargetValid(const TargetState& state){auto* current=CGameWorld::GetInstance().FindNpc(state.id);return current==state.actor&&current&&current->GetNpcData()&&current->GetNpcData()->nTemplateID==state.templateID;}
int Reduction(CRole* role){
    INT64 sum=0;for(const auto& effect:ActiveFor(role))if(effect.id%100000==1043)sum+=effect.value;
    if(sum<0)sum=-sum;return int(std::clamp<INT64>(sum,0,10000));
}
void Apply(TargetState& state,CRole* evidenceOwner,const char* cause){
    if(!TargetValid(state)){state.applied=0;return;}
    // One 1043 debuff per target. Overlapping fields never duplicate the same
    // caster's entry, and the strongest currently valid caster wins.
    int wanted=0;for(auto it=state.contributors.begin();it!=state.contributors.end();){const auto owner=owners.find(it->first);if(owner==owners.end()||!OwnerValid(it->first,owner->second))it=state.contributors.erase(it);else{wanted=(std::max)(wanted,it->second);++it;}}
    if(wanted==state.applied)return;
    const int before=state.actor->GetAttr(catMaxPhyAtk),old=state.applied,delta=old-wanted;
    for(int attr:AttackAttrs)state.actor->GetAttrList().AddAttrB(state.actor,attr,delta);
    state.applied=wanted;
    if(Evidence(evidenceOwner))INF("WS dragon smoke owner=%u target=%u template=%d previous=%d rate=%d before=%d after=%d cause=%s",evidenceOwner->GetObjID(),state.id,state.templateID,old,wanted,before,state.actor->GetAttr(catMaxPhyAtk),cause);
}
void Remove(unsigned owner,unsigned target,CRole* evidenceOwner,const char* cause){
    auto found=targets.find(target);if(found==targets.end())return;auto& state=found->second;state.contributors.erase(owner);Apply(state,evidenceOwner,cause);if(state.contributors.empty())targets.erase(found);
}
void DropMembers(unsigned id,Owned& state,CRole* evidenceOwner,const char* cause){for(const auto& member:state.members)Remove(id,member.first,evidenceOwner,cause);state.members.clear();}
bool FieldValid(const Field& field,CRole* owner){
    auto* live=CGameWorld::GetInstance().FindMissile(field.id);if(live!=field.actor||!live||live->IsDeleteSelf()||live->GetOwnerID()!=owner->GetObjID()||live->GetScene()!=owner->GetScene()||!live->GetRegion())return false;
    const int type=live->GetTemplateID();const auto* source=live->GetSpellData();return type>=15420&&type<=15424&&source&&source->m_nID==1542;
}
bool Reconcile(unsigned id,Owned& state){
    if(!OwnerValid(id,state)){CRole* evidence=CGameWorld::GetInstance().FindRole(id)==state.actor&&state.actor&&state.actor->GetSessionID()==state.session?state.actor:nullptr;DropMembers(id,state,evidence,"owner-invalid");state.fields.clear();return false;}
    CRole* owner=state.actor;
    for(auto field=state.fields.begin();field!=state.fields.end();)if(!FieldValid(field->second,owner))field=state.fields.erase(field);else ++field;
    if(state.fields.empty()){DropMembers(id,state,owner,"field-removed");return false;}
    const int rate=Reduction(owner);
    if(!rate){DropMembers(id,state,owner,"entry-withdrawn");return true;}
    std::map<unsigned,CNpc*> next;
    for(const auto& entry:state.fields){auto* field=entry.second.actor;const auto* source=field->GetSpellData();
        // Use the actual missile's authored geometry and the existing native
        // enemy-NPC scan template. This never casts Corrosion or adds15425.
        CSpell* shape=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(15425,source->m_nLevel,0);if(!shape){static bool reported=false;if(!reported){reported=true;CRI("WS dragon1043 missing native NPC scan template15425");}continue;}
        CTargetScanner scanner;if(!scanner.Init(owner,field,shape,field->GetFaceDirection(),field->GetX(),field->GetY(),field->GetZ()))continue;
        scanner.SetCenterPt(field->GetX(),field->GetY(),field->GetZ());scanner.SetTargetPt(field->GetX(),field->GetY(),field->GetZ());
        if(!scanner.Scan(field->GetRegion(),owner))continue;
        const int limit=shape->GetAttr(satMaxTargetCount);if(limit<=0)continue;int accepted=0;scanner.BeginTarget();
        while(TARGET_NODE* node=scanner.NextTarget()){
            auto* npc=CGameWorld::GetInstance().FindNpc(node->dwTargetID);if(!npc||npc->IsDead()||npc->IsDeleteSelf()||npc->GetHostID()!=INVALID_OBJECT_ID||!npc->GetNpcData()||npc->GetNpcData()->nQuality>=6||npc->GetScene()!=field->GetScene())continue;
            if(accepted++>=limit)break;next[npc->GetObjID()]=npc;
        }
    }
    for(const auto& member:state.members)if(!next.count(member.first))Remove(id,member.first,owner,"left-field-or-invalid");
    for(const auto& member:next){auto& target=targets[member.first];if(target.actor!=member.second||!TargetValid(target)){target={};target.actor=member.second;target.id=member.first;target.templateID=member.second->GetNpcData()->nTemplateID;}
        target.contributors[id]=rate;Apply(target,owner,"inside-field");
    }
    state.members.swap(next);return true;
}
}}}
namespace cqyh { namespace dragon {
void SmokePulse(CMissile* field){
    if(!field||field->GetTemplateID()<15420||field->GetTemplateID()>15424||!field->GetSpellData()||field->GetSpellData()->m_nID!=1542)return;
    auto* owner=CGameWorld::GetInstance().FindRole(field->GetOwnerID());if(!owner||owner->IsLoading()||owner->IsDead()||field->GetScene()!=owner->GetScene())return;
    const unsigned id=owner->GetObjID();auto found=owners.find(id);
    if(found!=owners.end()&&(found->second.actor!=owner||found->second.session!=owner->GetSessionID())){DropMembers(id,found->second,nullptr,"session-changed");owners.erase(found);found=owners.end();}
    if(found==owners.end()&&!Reduction(owner))return;
    auto& state=owners[id];state.actor=owner;state.session=owner->GetSessionID();state.fields[field->GetObjID()]={field,field->GetObjID()};state.next=Now()+CONVERT_TIME(250);
    if(!Reconcile(id,state))owners.erase(id);
}
void SmokeTick(CRole* owner){
    if(!owner)return;auto found=owners.find(owner->GetObjID());if(found==owners.end())return;const unsigned now=Now();if(now<found->second.next)return;found->second.next=now+CONVERT_TIME(250);
    if(!Reconcile(found->first,found->second))owners.erase(found);
}
void SmokeForget(CRole* owner){
    if(!owner)return;auto found=owners.find(owner->GetObjID());if(found==owners.end()||found->second.actor!=owner)return;DropMembers(found->first,found->second,owner,"owner-forgotten");owners.erase(found);
}
}}
