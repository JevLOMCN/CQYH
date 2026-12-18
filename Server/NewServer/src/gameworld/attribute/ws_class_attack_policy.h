#pragma once
#include "char_def.h"
#include "spell_def.h"

// Select the offensive source only. Spell attack/judge types still determine
// mitigation, hit rules, event flags and client presentation.
namespace WsClassAttackPolicy
{
    inline int SourceType(int roleClass, int declaredType, bool isPlayer)
    {
        if (!isPlayer || declaredType <= spatNone || declaredType >= spatTotal)
            return declaredType;
        switch (roleClass)
        {
        case clsRogue: return spatStab;
        case clsArcher: return spatArchery;
        case clsSpear: return spatPhy;
        case clsSorcerer: return spatMag;
        default: return declaredType;
        }
    }
}
