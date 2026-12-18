"""Review-only support integration diffs; never mutate public source."""
from pathlib import Path
import difflib
BASE=Path(__file__).resolve().parent;REPO=BASE.parents[3]
def emit(name,changes):
    original={};modified={}
    for rel,needle,replacement in changes:
        before=modified.get(rel,(REPO/rel).read_text(encoding='utf-8-sig'));original.setdefault(rel,before)
        assert before.count(needle)==1,(rel,needle)
        modified[rel]=before.replace(needle,replacement)
    text=''.join(''.join(difflib.unified_diff(original[r].splitlines(True),v.splitlines(True),fromfile='a/'+r,tofile='b/'+r)) for r,v in modified.items())
    (BASE/name).write_text(text,encoding='utf-8')
    # Full local copies allow compiler checks without editing public sources.
    for rel,value in modified.items():
        out=BASE/'review-public'/Path(name).stem/rel;out.parent.mkdir(parents=True,exist_ok=True);out.write_text(value,encoding='utf-8')
def main():
    # Both supplemental diffs are based on the current public file. Apply
    # carefully after the small core patch, preserving Mage/Warrior hooks.
    emit('PUBLIC_SHIELD_INTEGRATION.patch',[
      ('Server/NewServer/src/gameworld/attribute/char_modifier.cpp','    if (family == 1541)','    if (family == 3025)return cqyh::taoist::OnCast(caster,family,phase);\n    if (family == 1541)'),
      ('Server/NewServer/src/gameworld/spell/spell_bullet.cpp','#include "warrior_skills.h"','#include "warrior_skills.h"\n#include "taoist_skills.h"'),
      ('Server/NewServer/src/gameworld/spell/spell_bullet.cpp','\tm_llEffectValue = cqyh::archer::ScaleRapid(this, m_llEffectValue);','\tm_llEffectValue = cqyh::archer::ScaleRapid(this, m_llEffectValue);\n\tcqyh::taoist::AdjustDamage(this);')])
    emit('PUBLIC_MOON_INTEGRATION.patch',[
      ('Server/NewServer/src/gameworld/attribute/char_modifier.cpp','    if (family == 1541)','    if (family == 3024)return cqyh::taoist::OnCast(caster,family,phase);\n    if (family == 1541)'),
      ('Server/NewServer/src/gameworld/attribute/char_modifier.cpp','    PROCESS_SUCCESS(poRole->GetPetCount() >= nParam1);','    if(poRole->GetClass()==clsTaoist && poRole->GetPendingSpell() && (poRole->GetPendingSpell()->GetID()==3003 || poRole->GetPendingSpell()->GetID()==3008))\n        return cqyh::taoist::CorePetCount(poRole)<nParam1?mrcTrue:mrcFalse;\n    PROCESS_SUCCESS(poRole->GetPetCount() >= nParam1);'),
      ('Server/NewServer/src/gameworld/object/npc.cpp','#include "rogue_guard.h"','#include "rogue_guard.h"\n#include "taoist_skills.h"'),
      ('Server/NewServer/src/gameworld/object/npc.cpp','    if (!cqyh::rogue_guard::Tick(this)) return TRUE;','    if (!cqyh::rogue_guard::Tick(this)) return TRUE;\n    if (!cqyh::taoist::TickMoon(this)) return TRUE;')])
    emit('PUBLIC_STRENGTHEN_INTEGRATION.patch',[
      ('Server/NewServer/src/gameworld/spell/spell_instance.cpp','#include "spear_skills.h"','#include "spear_skills.h"\n#include "taoist_skills.h"'),
      ('Server/NewServer/src/gameworld/spell/spell_instance.cpp','\tchargedThrust=cqyh::spear::ConsumeThrust(poCaster,this);','\tchargedThrust=cqyh::spear::ConsumeThrust(poCaster,this);\n\tcqyh::taoist::AfterCast(poCaster,this);'),
      ('Server/NewServer/src/gameworld/spell/spell_bullet.cpp','#include "warrior_skills.h"','#include "warrior_skills.h"\n#include "taoist_skills.h"'),
      ('Server/NewServer/src/gameworld/spell/spell_bullet.cpp','\t\tconst INT32 hpBeforeDamage = poTarget->GetHp();','\t\tcqyh::taoist::BeforeApplyDamage(this);\n\t\tconst INT32 hpBeforeDamage = poTarget->GetHp();'),
      ('Server/NewServer/src/gameworld/spell/spell_bullet.cpp','\tcqyh::warrior::Resolved(this);','\tcqyh::taoist::AfterDamage(this);\n\tcqyh::warrior::Resolved(this);')])
    emit('PUBLIC_SWITCH_INTEGRATION.patch',[
      ('Server/NewServer/src/gameworld/message/spell_handler.cpp',
       '\tLOG_PROCESS_ERROR_RET_CODE(poSpell->GetAttr(satCastType) == spctSwitch, errSpellUnknown);',
       '\t// WS type5 Taoist timed self casts must use the normal role path:\n\t// this preserves MP, bag-rune durability, CC and authored cooldowns.\n\tif(poRole->GetClass()==clsTaoist && poSpell->GetAttr(satCastType)==spctActive\n\t\t&& (poSpell->GetID()==3025 || (poSpell->GetID()==3015 && poSpell->GetRuneSlot()==2)))\n\t{\n\t\tPROCESS_ERROR_RET_CODE(!poRole->IsFreeMode(), errFreeMode);\n\t\tnResult=poRole->CastSpell(poSpell,poRole,poRole->GetX(),poRole->GetY(),poRole->GetZ());\n\t\tLOG_PROCESS_ERROR_RET_CODE(nResult==errSuccess,nResult);\n\t\treturn;\n\t}\n\tLOG_PROCESS_ERROR_RET_CODE(poSpell->GetAttr(satCastType) == spctSwitch, errSpellUnknown);')])
    print('Prepared shield, moon and strengthen review diffs; shared headers/hooks must be merged once; no public edits')
if __name__=='__main__':main()
