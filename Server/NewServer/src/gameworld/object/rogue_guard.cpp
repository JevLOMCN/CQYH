#include "stdafx.h"
#include "rogue_guard.h"
#include "role.h"
#include "npc.h"
#include "scene.h"
#include "game_world.h"
#include "spell_instance.h"
#include "spell_bullet.h"
#include "spell_config.h"
#include <map>

namespace cqyh { namespace rogue_guard {
namespace {
struct State { CNpc* npc; CRole* owner; CScene* scene; UINT32 ownerID; int expires; int rune; int rank; int range; };
// Destructors invoke cleanup; do not depend on cross-TU static destruction.
std::map<UINT32,State>& guards = *new std::map<UINT32,State>;
using Iterator = std::map<UINT32,State>::iterator;
void End(Iterator it)
{
    const UINT32 id=it->first;const State state=it->second;guards.erase(it);
    CRole* owner=CGameWorld::GetInstance().FindRole(state.ownerID);
    if (owner==state.owner)
    {
        for (int aid=15460;aid<=15463;++aid)
            if (CAuraInstance* aura=owner->GetFirstAura(aid))
                if (aura->GetCasterID()==id) owner->RemoveAura(aura,TRUE);
        if(CAuraInstance* aura=owner->GetFirstAura(15468))
            if(aura->GetCasterID()==id)owner->RemoveAura(aura,TRUE);
    }
    if (CGameWorld::GetInstance().FindNpc(id)==state.npc) state.npc->DeleteSelf();
}
bool Valid(const State& s)
{
    CRole* owner=CGameWorld::GetInstance().FindRole(s.ownerID);
    return owner==s.owner && owner && owner->GetState()==rsPlaying && !owner->IsDead()
        && !owner->IsLoading() && owner->GetScene()==s.scene;
}
}

void ForgetOwner(CRole* owner)
{
    for(auto it=guards.begin();it!=guards.end();)
        if(it->second.owner==owner){auto old=it++;End(old);}else ++it;
}
void Forget(CNpc* npc)
{
    if(!npc)return;
    auto it=guards.find(npc->GetObjID());
    if(it!=guards.end() && it->second.npc==npc) End(it);
}
bool Tick(CNpc* npc)
{
    if(!npc)return true;
    auto it=guards.find(npc->GetObjID());
    if(it==guards.end() || it->second.npc!=npc)return true;
    if(!Valid(it->second) || npc->IsDead() || npc->IsDeleteSelf()
        || CGameWorld::GetInstance().GetGameFrame()>=it->second.expires)
    {End(it);return false;}
    return true;
}
int Summon(CCharacter* caster)
{
    if(!caster || caster->GetObjType()!=otRole || caster->IsDead())return mrcFalse;
    CRole* owner=static_cast<CRole*>(caster);
    CSpellInstance* spell=owner->GetPendingSpell();
    if(!spell || spell->GetID()!=1546 || !owner->GetScene())return mrcFalse;
    const int rune=spell->GetRuneSlot(),rank=spell->GetLevel();
    if(rune<0 || rune>3 || rank<0 || rank>3)return mrcFalse;
    INT64 x,y,z;spell->GetScanner().GetTargetPt(x,y,z);
    CScene* scene=owner->GetScene();const ZONE_DATA* zone=nullptr;const GRID_DATA* grid=nullptr;
    if(!scene->GetLowerGrid(x,y,owner->GetZ()+GRID_WIDTH,zone,grid) || !grid || grid->bBlockMove || grid->bOutOfPoly)return mrcFalse;
    const int templates[]={2491,2492,2494,2493};
    CNpc* npc=scene->SpawnNpc(templates[rune],x,y,grid->uHighLayer*GRID_LAYER_HEIGHT,owner->GetFaceDirection(),owner->GetObjID(),nullptr);
    if(!npc)return mrcFalse;
    ForgetOwner(owner); // A failed placement must not destroy the previous guard.
    npc->SetIsSummoned(TRUE);npc->SetGenerateDrop(FALSE);npc->SetHighestSpellLevel(rank);
    const int ironHP[]={3000,3500,4000,5000};
    const int hpRate=rune==2?ironHP[rank]:2500+500*rank;
    const int hp=100+static_cast<int>(static_cast<INT64>(owner->GetAttr(catMaxHp))*hpRate/RATE_MAX);
    npc->GetAttrList().SetAttrA(npc,catMaxHp,hp);npc->DirectlyHpChange(hp);
    const int lifetime=spell->GetExParam()->m_nX[rune==3?1:0]*1000;
    const int range=rune==3?spell->GetExParam()->m_nX[0]:4;
    if(lifetime<=0 || lifetime>60000){npc->DeleteSelf();return mrcFalse;}
    const int expires=static_cast<int>(CGameWorld::GetInstance().GetGameFrame()+CONVERT_TIME(lifetime));
    guards[npc->GetObjID()]={npc,owner,scene,owner->GetObjID(),expires,rune,rank,range};
    CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(15460+rune);
    if(!aura || !owner->AppendAura(aura,npc,npc->GetObjID(),spell->GetExParam(),CONVERT_TIME(lifetime),0,1546,rank))
    {Forget(npc);return mrcFalse;}
    if(CAura* visual=CSpellConfig::GetInstance().FindAuraTemplate(15464))
        npc->AppendAura(visual,owner,owner->GetObjID(),spell->GetExParam(),CONVERT_TIME(lifetime),0,1546,rank);
    if(CAura* protection=CSpellConfig::GetInstance().FindAuraTemplate(15468))
        owner->AppendAura(protection,npc,npc->GetObjID(),spell->GetExParam(),CONVERT_TIME(lifetime),0,1546,rank);
    return mrcTrue;
}
int Share(CBullet* bullet)
{
    if(!bullet || bullet->GetEffectValue()<=0)return mrcFalse;
    CCharacter* target=bullet->GetTarget();
    if(!target)return mrcFalse;
    for(const auto& entry:guards)
    {
        const State& s=entry.second;
        if(s.owner!=target || !Valid(s) || s.npc->IsDead() || s.npc->IsDeleteSelf() || s.npc->GetHp()<=0)continue;
        if(CGameWorld::GetInstance().GetGameFrame()>=s.expires)continue;
        // The shipped description promises spell protection but exposes no
        // numeric coefficient. This10% reconstruction is explicit in manifest.
        const int type=bullet->GetSpellAttr(satAttackType);
        if(type==spatMag || type==spatTao)
            bullet->SetEffectValue(bullet->GetEffectValue()*9000/RATE_MAX);
        const int range=s.range;
        if(g_Abs(target->GetX()-s.npc->GetX())>range*GRID_WIDTH || g_Abs(target->GetY()-s.npc->GetY())>range*GRID_WIDTH)continue;
        const int rates[]={1000,1000,2000,3000};
        const int rate=s.rune==1?2000:s.rune>=2?1000:rates[s.rank];
        const int damage=static_cast<int>(bullet->GetEffectValue()*rate/RATE_MAX);
        const int shared=g_Min(damage,s.npc->GetHp());
        if(shared<=0)return mrcFalse;
        s.npc->DirectlyHpChange(-shared);bullet->SetEffectValue(bullet->GetEffectValue()-shared);
        return mrcTrue;
    }
    return mrcFalse;
}
}}
