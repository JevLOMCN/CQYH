#include "stdafx.h"
#include "mage_guard_capture.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "scene.h"
#include "game_world.h"
#include "spell_instance.h"
#include "pet_data.h"

namespace cqyh { namespace mage_guard {
namespace {
bool Guard(int spell,int target)
{
    // Exact live/client templates, never friendly NPCs selected by name.
    return spell==2555?(target==1091 || target==1191):spell==2556 && target==1192;
}
CNpc* Target(CRole* owner,CSpellInstance* spell)
{
    CCharacter* actor=CGameWorld::GetInstance().FindValidCharacter(spell->GetScanner().GetLockedTarget());
    if(!actor || actor->GetObjType()!=otNpc || actor->IsDead() || actor->IsDeleteSelf() || actor->GetHostID()!=INVALID_OBJECT_ID || actor->GetScene()!=owner->GetScene())return nullptr;
    CNpc* npc=static_cast<CNpc*>(actor);
    return npc->GetPetType()==0 && npc->GetNpcData() && Guard(spell->GetID(),npc->GetNpcData()->nTemplateID)?npc:nullptr;
}
}
int OnCast(CCharacter* actor,int family,int phase)
{
    if(!actor || actor->IsDead() || (family!=2555 && family!=2556))return mrcFalse;
    if(phase==3)
    {
        if(actor->GetObjType()!=otNpc || actor->IsDeleteSelf() || actor->GetHostID()!=INVALID_OBJECT_ID)return mrcFalse;
        CNpc* npc=static_cast<CNpc*>(actor);
        return npc->GetPetType()==0 && npc->GetNpcData() && Guard(family,npc->GetNpcData()->nTemplateID)?mrcTrue:mrcFalse;
    }
    if(actor->GetObjType()!=otRole)return mrcFalse;
    CRole* owner=static_cast<CRole*>(actor);
    CSpellInstance* spell=owner->GetPendingSpell();
    if(!spell || spell->GetID()!=family || !owner->GetScene() || owner->IsLoading())return mrcFalse;
    if(owner->GetPetCount()>=owner->GetMaxPetCount() || !GetPetData(3,0))return mrcFalse;
    // Caster checks precede scanner initialization. Validate the requested
    // guard in TargetCheckNode, then resolve the locked object only at cast.
    if(phase==2)return mrcTrue;
    CNpc* target=Target(owner,spell);
    if(phase!=0 || !target)return mrcFalse;
    // Reuse the proven Mage pet contract. Two hours / level7 are explicit
    // reconstruction from native Charm, not an interpretation of orphan X1=1650.
    CNpc* pet=owner->GetScene()->SpawnPet(target->GetNpcData()->nTemplateID,
        target->GetX(),target->GetY(),target->GetZ(),target->GetFaceDirection(),owner->GetObjID(),nullptr,soatNoPerforSpawn);
    if(!pet)return mrcFalse;
    if(!pet->TransformToPet(3,0,0,7,CONVERT_TIME(7200000),0))
    {pet->SetGenerateDrop(FALSE);pet->DeleteSelf();return mrcFalse;}
    if(!owner->AddPet(pet->GetObjID(),3))
    {pet->DeleteSelf();return mrcFalse;}
    // Reserve the replacement before consuming the wild source. A capacity
    // or allocation failure leaves the source guard available for another cast.
    target->SetGenerateDrop(FALSE);
    if(!target->Die(cdrSilent))
    {owner->DelPet(pet->GetObjID());pet->DeleteSelf();return mrcFalse;}
    target->RemoveCorpse();
    pet->SetHp(pet->GetAttr(catMaxHp));
    return mrcTrue;
}
}}
