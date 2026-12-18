#include "stdafx.h"
#include "mount_effects.h"
#include "role.h"
#include "mount_data.h"
#include "data_manager.h"
#include "spell_config.h"
#include "spell.h"
#include "spell_bullet.h"
#include "modifier_tree.h"
#include "game_world.h"
#include "ws_mount_defaults.h"
#include "mount_effect_nodes.h"
#include "spell_instance.h"
#include "spell_set.h"
#include "missile.h"
#include "missile_data.h"
#include "scene.h"
#include "scene_data.h"
#include "message_handler.h"
#include "region.h"
#include <array>
#include <map>
#include <fstream>
#include <sstream>
#include <set>
#include <utility>
namespace cqyh { namespace mount {
namespace {
void ExtendedRefresh(CRole*);
void ExtendedTick(CRole*);
void ExtendedDismount(CRole*,const std::set<int>&);
bool ExtendedOutgoing(CBullet*);
const Defaults& Settings() {
    static const Defaults settings=[] {
        Defaults values;
        std::ifstream file("commonconfig/setting/ws_mount_defaults.txt");
        std::string line,key,extra;int value=0;
        while(std::getline(file,line)) {
            if(line.empty()||line[0]=='#')continue;
            std::istringstream row(line);
            if(!(row>>key>>value)||row>>extra||!values.Set(key,value))
                WRN("WS mount reconstructed defaults: invalid row (kept default): %s",line.c_str());
        }
        return values;
    }();
    return settings;
}
std::set<int> Active(CRole* role,int current) {
    std::set<int> owned,active;
    role->BeginMount();for(int id=role->NextMount();id;id=role->NextMount())owned.insert(id);
    if(owned.count(current))active.insert(current);
    const int count=std::clamp(role->GetMountSoulSlotCount(),0,MOUNT_SOUL_MAX_SLOTS);
    for(int i=0;i<count;++i)if(owned.count(role->GetMountSoul(i)))active.insert(role->GetMountSoul(i));
    return active;
}
CAuraInstance* Find(CRole* role,int id) {
    auto* info=CSpellConfig::GetInstance().FindAuraTemplate(id);if(!info)return NULL;
    const int kind=info->GetAttr(aatType);if(kind<auetNone||kind>=auetTotal)return NULL;
    auto* a=role->GetAuraList().BeginAura(kind);
    while((a=role->GetAuraList().NextAura(kind,a))!=NULL)
        if(a->GetID()==id&&!a->NeedRemove()&&a->GetCasterID()==role->GetObjID())return a;
    return NULL;
}
void Remove(CRole* role,int id){if(auto* a=Find(role,id))role->RemoveAura(a,FALSE);}
void Apply(CRole* role,int id) {
    if(Find(role,id))return;
    if(auto* info=CSpellConfig::GetInstance().FindAuraTemplate(id))
        role->AppendAura(info,role,role->GetObjID(),NULL,0,0,0,0);
}
void Timed(CRole* role,int id,int duration,int x1=0,int x2=0) {
    if(Find(role,id))return;
    if(auto* info=CSpellConfig::GetInstance().FindAuraTemplate(id)) {
        ExtraParam p={};p.m_nX[0]=x1;p.m_nX[1]=x2;
        role->AppendAura(info,role,role->GetObjID(),&p,CONVERT_TIME(duration),1,0,0);
    }
}
int TigerPenetration(CCharacter* character) {
    if(!character||character->GetObjType()!=otRole)return 0;
    auto* aura=Find(static_cast<CRole*>(character),45992);
    return aura?std::clamp(aura->GetExtraParam()->m_nX[0],0,10000):0;
}
bool IsSlow(CAura* aura,const ExtraParam* params) {
    if(!aura||aura->GetAttr(aatCategory)!=acNegative)return false;
    auto value=[&](const ModifierParam& p){return params&&p.nXType>=1&&p.nXType<=4?params->m_nX[p.nXType-1]:p.nParam;};
    std::vector<int> pending{aura->GetAttr(aatOnAppend),aura->GetAttr(aatAfterStack)};
    std::set<int> visited;
    while(!pending.empty()&&visited.size()<512) {
        int id=pending.back();pending.pop_back();if(!id||!visited.insert(id).second)continue;
        auto* node=CModifierTree::GetInstance().GetGlobalNode(id);if(!node)continue;
        if(node->nType==mttCharacter&&(node->nKey==1||node->nKey==2)) {
            const int attr=value(node->Param[0]);
            if((attr==catWalkSpeed||attr==catRunSpeed)&&value(node->Param[1])>0)return true;
        }
        pending.push_back(node->nTrueRetNode);pending.push_back(node->nFalseRetNode);pending.push_back(node->nNextNode);
    }
    return false;
}
bool CleanseReady(CRole* role,bool reserve) {
    if(role->GetState()!=rsPlaying||role->IsDead()||!Active(role,role->GetCurrentMountID()).count(54))return false;
    if(role->GetCurrentMountID())return true;
    const int key=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,45993);
    if(!role->GetCoolDown().CheckReady(key))return false;
    if(reserve){int frames=CONVERT_TIME(Settings().tigerCleanseCooldownMs);role->AddCooldown(key,frames);}
    return true;
}
}
int RidingRate(CRole* role,int authoredRate) {
    int result=authoredRate>0?-authoredRate:authoredRate;
    if(!Active(role,role->GetCurrentMountID()).count(40))return result;
    role->BeginMount();
    for(int id=role->NextMount();id;id=role->NextMount()) {
        const auto* entry=CDataManager<MOUNT_ENTRY>::GetInstance().GetData(id);
        if(!entry)continue;
        int rate=entry->m_nSpeedModificationRate;if(rate>0)rate=-rate;
        if(rate>-RATE_MAX&&rate<result)result=rate;
    }
    return result;
}
void RefreshEffects(CRole* role) {
    const auto active=Active(role,role->GetCurrentMountID());
    if(role->GetCurrentMountID()!=0) {
        auto* riding=Find(role,2555);
        const auto* data=CDataManager<MOUNT_ENTRY>::GetInstance().GetData(role->GetCurrentMountID());
        int previous=0;
        if(riding&&data&&riding->GetExtraData(1,previous)) {
            const int rate=RidingRate(role,data->m_nSpeedModificationRate);
            if(rate!=previous){role->GetAttrList().AddAttrB(role,catRunSpeed,rate-previous);riding->SetExtraData(1,rate);}
        }
    }
    if(role->GetCurrentMountID()==0)Remove(role,2555);
    const bool baize=role->GetCurrentMountID()!=0&&(active.count(1)||active.count(8));
    // Keep the configured Baize base damage (user override:8). Its additional
    // acceleration has no recovered numerical node; do not invent a speed bonus.
    if(baize)Apply(role,45870);else Remove(role,45870);
    // These authored attribute auras are self-owned and rollback on dismount or
    // soul replacement. No ownership/skill-book operation alone grants stats.
    for(const auto& entry: {std::pair<int,int>{6,45873},{25,45924},{43,45965},{47,45972}}) {
        if(role->GetCurrentMountID()!=0&&active.count(entry.first))Apply(role,entry.second);
        else Remove(role,entry.second);
    }
    if(role->GetCurrentMountID()!=0&&active.count(56))
        Timed(role,45997,1987200000,Settings().waveDodge,Settings().waveAgility);
    else Remove(role,45997);
    ExtendedRefresh(role);
}
void Tick(CRole* role) {
    if(!role||role->GetState()!=rsPlaying||role->IsLoading()||role->IsDead())return;
    const unsigned interval=(std::max)(1,GAME_FPS/2);
    if(CGameWorld::GetInstance().GetGameFrame()%interval!=role->GetObjID()%interval)return;
    ExtendedTick(role);
    if(!CleanseReady(role,false))return;
    // Snapshot before rollback: native aura removal mutates the traversal lists.
    std::vector<CAuraInstance*> slows;
    for(int kind=auetNone;kind<auetTotal;++kind){
        auto* a=role->GetAuraList().BeginAura(kind);
        while((a=role->GetAuraList().NextAura(kind,a))!=NULL)
            if(!a->NeedRemove()&&IsSlow(a,a->GetExtraParam()))slows.push_back(a);
    }
    if(!slows.empty()&&CleanseReady(role,true))for(auto* a:slows)role->RemoveAura(a,TRUE);
}
bool BlocksSlow(CCharacter* target,CCharacter* caster,CAura* aura,const ExtraParam* params) {
    if(!target||target->GetObjType()!=otRole||!caster||caster==target||!IsSlow(aura,params))return false;
    auto* role=static_cast<CRole*>(target);
    // While riding: immunity. Off mount: one cleanse, not permanent immunity.
    if(!role->GetCurrentMountID())return false;
    return CleanseReady(role,false);
}
long long Defense(CCharacter* caster,long long value){const int rate=TigerPenetration(caster);return rate>0?Penetrated(value,rate):value;}
long long Resistance(CCharacter* caster,long long value){const int rate=TigerPenetration(caster);return rate>0&&value>0?Penetrated(value,rate):value;}
void Outgoing(CBullet* bullet) {
    if(!bullet||bullet->GetBulletType()!=betDamage||bullet->GetEffectValue()<0)return;
    if(ExtendedOutgoing(bullet))return;
    auto* source=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!source||source->GetObjType()!=otRole)return;
}
void DismountEffects(CRole* role,int previousMount) {
    const auto active=Active(role,previousMount);
    Remove(role,45870);
    for(int aura:{45873,45924,45965,45972,45997})Remove(role,aura);
    if(role->GetState()!=rsPlaying||role->IsLoading()||role->IsDead()||role->GetHp()<=0){ExtendedRefresh(role);return;}
    ExtendedDismount(role,active);
    for(int id:active)if(id==46||id==54) {
        const int aura=id==46?45969:45992;
        // Keep the original cooldown keys while correcting the displayed aura.
        const int key=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,id==46?45968:45991);
        if(!role->GetCoolDown().CheckReady(key)||!CSpellConfig::GetInstance().FindAuraTemplate(aura))continue;
        const auto& s=Settings();
        int frames=CONVERT_TIME(id==46?s.xuanCooldownMs:s.tigerCooldownMs);role->AddCooldown(key,frames);
        Timed(role,aura,id==46?s.xuanDurationMs:s.tigerDurationMs,id==46?s.xuanHoly:s.tigerPenetration);
    }
    // Rebuild using original spell range/type/native damage formula. The
    // recovered authored cooldown buffs45961/45979 both specify180 seconds.
    for(int mountId:active){
        const int spellId=mountId==40?45956:mountId==48?45976:0;
        const int cooldownAura=mountId==40?45961:mountId==48?45979:0;
        if(!spellId)continue;
        const int key=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,spellId);
        if(!role->GetCoolDown().CheckReady(key))continue;
        auto* spell=CSpellConfig::GetInstance().FindSpellTemplate(spellId,0,0);
        if(!spell)continue;
        int frames=CONVERT_TIME(180000);
        role->AddCooldown(key,frames); // reserve before casting: no repeated-removal double fire
        Apply(role,cooldownAura);
        role->CastInstantSpell(role,spell,NULL,role->GetX(),role->GetY(),role->GetZ());
    }
}
#include "mount_runtime.inc"
} }
