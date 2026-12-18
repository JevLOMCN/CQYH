#include "stdafx.h"
#include "rogue_smoke.h"
#include "rogue_combo.h"
#include "spell_bullet.h"
#include "game_world.h"
namespace cqyh { namespace rogue_smoke {
void BeforeDamage(CBullet* bullet)
{
    if(!bullet)return;
    CCharacter* target=bullet->GetTarget();
    if(!target || target->GetObjType()!=otNpc)return;
    CCharacter* caster=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CSpell* skill=caster?cqyh::rogue::Learned(caster,1542):nullptr;
    if(!skill || skill->GetRuneSlot()!=2)return;
    for(int type=auetNone;type<auetTotal;++type)
    {
        CAuraInstance* aura=target->GetAuraList().BeginAura(type);
        while((aura=target->GetAuraList().NextAura(type,aura))!=nullptr)
            if(!aura->NeedRemove() && aura->GetID()==15425 && aura->GetCasterID()==caster->GetObjID())
            {
                bullet->SetSpellAttr(satIgnoreDefense,1);
                return;
            }
    }
}
}}
