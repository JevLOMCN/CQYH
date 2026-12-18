#include "stdafx.h"
#include "rogue_blink.h"
#include "rogue_combo.h"
#include "character.h"
#include "spell_instance.h"
#include "spell_config.h"
#include "game_world.h"
#include "scene.h"
#include <map>
#include <vector>
namespace cqyh { namespace rogue_blink {
namespace {
struct Field { INT64 x,y; int scene; UINT32 created; };
// Role destruction calls Forget; follow the existing guard registry's
// process-lifetime storage so cross-TU shutdown cannot destroy it first.
std::map<UINT32,std::vector<Field>>& fields=*new std::map<UINT32,std::vector<Field>>;
bool Child(CCharacter* owner,int id,int rank)
{
    CSpell* spell=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(id,rank,0);
    return spell && owner->CastInstantSpell(owner,spell,owner,owner->GetX(),owner->GetY(),owner->GetZ())==errSuccess;
}
}
void Arrived(CCharacter* owner,CSpellInstance* spell)
{
    if(!owner || !spell || spell->GetID()!=1537)return;
    if(spell->GetRuneSlot()==1)
    {
        // WS describes a short post-blink kill window but ships no duration.
        // Keep an explicit three-second server reconstruction, separate from
        // native X1 (arrival damage coefficient), and never reset this timer.
        INT32 window=CONVERT_TIME(3000);
        owner->AddCooldown(MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,1537),window);
        Child(owner,15370,spell->GetLevel());
    }
    else if(spell->GetRuneSlot()==4)
    {
        if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(15371))
            owner->AppendAura(data,owner,owner->GetObjID(),spell->GetExParam(),CONVERT_TIME(spell->GetExParam()->m_nX[0]),0,1537,spell->GetLevel());
    }
}
int Pulse(CCharacter* owner)
{
    if(!owner || owner->IsDead() || !owner->GetScene() || owner->GetMoveState()==CMS_STAND)return mrcFalse;
    CAuraInstance* aura=owner->GetPendingAura();
    if(!aura || aura->GetID()!=15371)return mrcFalse;
    const UINT32 now=CGameWorld::GetInstance().GetGameFrame();
    auto& list=fields[owner->GetObjID()];
    for(auto it=list.begin();it!=list.end();)
        if(now-it->created>=CONVERT_TIME(6000))it=list.erase(it);else ++it;
    const INT64 x=owner->GetX()/GRID_WIDTH,y=owner->GetY()/GRID_WIDTH;
    const int scene=owner->GetScene()->GetSceneID();
    for(const auto& field:list)if(field.scene==scene && field.x==x && field.y==y)return mrcFalse;
    // The actual field owns damage/PK checks and its six-second lifetime.
    // Register each visited tile only after the native child was accepted.
    if(!Child(owner,15372,aura->GetSpellLevel()))return mrcFalse;
    list.push_back({x,y,scene,now});return mrcTrue;
}
void Forget(CCharacter* owner){if(owner)fields.erase(owner->GetObjID());}
}}
