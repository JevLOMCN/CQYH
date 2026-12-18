#include "stdafx.h"
#include "rogue_poison.h"
#include "character.h"
#include "spell.h"
#include "spell_config.h"
#include "game_world.h"
#include "rogue_combo.h"
#include "spell_bullet.h"
namespace cqyh { namespace rogue_poison {
namespace {
bool Listed(CSpell* spell)
{
    if(!spell)return false;
    switch(spell->GetID())
    {
    case 2046:case 1536:case 1202:case 1035:case 3018:case 2532:return true;
    default:return false;
    }
}
}
bool Restricted(CCharacter* owner,CSpell* spell)
{
    return owner && Listed(spell) && owner->GetFirstAura(15337)!=nullptr;
}
void OnCastSuccess(CCharacter* owner,CSpell* spell)
{
    if(!owner || owner->IsDead() || !Listed(spell))return;
    CAuraInstance* mark=owner->GetFirstAura(15336);
    if(!mark || mark->NeedRemove())return;
    CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(15337);
    if(!data)return;
    CCharacter* caster=CGameWorld::GetInstance().FindValidCharacter(mark->GetCasterID());
    // Native AppendAura requires a live source object. Never relabel the
    // restrained victim as its own poisoner when that source has departed.
    if(!caster)return;
    ExtraParam params=*mark->GetExtraParam();
    owner->AppendAura(data,caster,mark->GetCasterID(),&params,CONVERT_TIME(6000),0,1533,mark->GetSpellLevel());
}
void AfterDefense(CBullet* bullet)
{
    if(!bullet)return;
    CCharacter* target=bullet->GetTarget();
    if(!target || target->GetObjType()!=otNpc || !target->GetHostID())return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CSpell* poison=owner?cqyh::rogue::Learned(owner,1533):nullptr;
    if(!poison || poison->GetRuneSlot()!=2 || !owner->GetFirstAura(15334))return;
    for(int type=auetNone;type<auetTotal;++type)
    {
        CAuraInstance* aura=target->GetAuraList().BeginAura(type);
        while((aura=target->GetAuraList().NextAura(type,aura))!=nullptr)
            if(!aura->NeedRemove() && (aura->GetID()==15331 || aura->GetID()==15304) && aura->GetCasterID()==owner->GetObjID())
            {
                // The shipped native X3 is the available fixed bonus. Apply
                // once after armor; no borrowed player/wild-monster bonus.
                bullet->SetEffectValue(bullet->GetEffectValue()+poison->GetExParam()->m_nX[2]);
                return;
            }
    }
}
}}
