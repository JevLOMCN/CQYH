"""Prepare a next-version module copy while the integration source stays frozen.

Never replaces frozen gameworld files or their public integration patch.
"""
from pathlib import Path
import difflib,hashlib,json
HERE=Path(__file__).resolve().parent
REPO=HERE.parents[3]

PET_FUNCTION=r'''
void PetStrengthen(CBullet* bullet)
{
    if(!bullet || bullet->GetBulletType()!=betDamage)return;
    CCharacter* actor=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    if(!actor || actor->GetObjType()!=otNpc || !target)return;
    CNpc* pet=static_cast<CNpc*>(actor);
    const PET_DATA* petData=GetPetData(pet->GetPetType(),pet->GetPetInitLevel());
    if(!pet->IsPet() || !petData || petData->nBornType!=petBornByMage)return;
    CRole* owner=CGameWorld::GetInstance().FindValidRole(pet->GetHostID());
    if(!Mage(owner) || owner->IsDead())return;
    CSpellSet* set=owner->GetSpellBook().GetSpellSet(2741);
    if(!set || set->GetLevel()<0 || set->GetEquipSlot()<qssPassiveBegin || set->GetEquipSlot()>=qssPassiveEnd)return;
    CSpell* passive=set->GetSpell();if(!passive)return;
    int count=0;bool registered=false;
    for(int i=0;i<std::clamp(owner->GetPetCount(),0,owner->GetMaxPetCount());++i)
    {
        CNpc* other=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
        if(!other || other->IsDead() || !other->IsPet() || other->GetHostID()!=owner->GetObjID()
           || other->GetScene()!=owner->GetScene())continue;
        const PET_DATA* otherData=GetPetData(other->GetPetType(),other->GetPetInitLevel());
        if(!otherData || otherData->nBornType!=petBornByMage)continue;
        ++count;if(other==pet)registered=true;
    }
    if(count<3 || !registered)return;
    // Native shipped X1/X2 have no unit label. Reconstruct them explicitly as
    // pre-defense flat points: reduced player amountX1, ordinary targetX2.
    const int value=passive->GetExParam()->m_nX[target->GetObjType()==otRole?0:1];
    bullet->SetX(bullet->GetX()+std::max(0,value));
}
'''

def main():
    cpp=REPO/'Server/NewServer/src/gameworld/object/mage_skills.cpp'
    header=REPO/'Server/NewServer/inc/gameworld/mage_skills.h'
    frozen=(HERE/'INTEGRATION_FROZEN.md').read_text(encoding='utf8')
    for p in (cpp,header,HERE/'PUBLIC_INTEGRATION.patch'):
        assert hashlib.sha256(p.read_bytes()).hexdigest() in frozen, 'Frozen source changed; review instead of overwriting'
    text=cpp.read_text(encoding='utf-8-sig')
    modified=text.replace('#include "class_skill_extra.h"','#include "class_skill_extra.h"\n#include "npc.h"\n#include "pet_data.h"')
    anchor='}\n}\nvoid Committed';assert modified.count(anchor)==1
    modified=modified.replace(anchor,'}\n'+PET_FUNCTION+'}\nvoid Committed')
    anchor='    if (!bullet)\n        return;\n    CCharacter* caster =';assert modified.count(anchor)==1
    modified=modified.replace(anchor,'    if (!bullet)\n        return;\n    PetStrengthen(bullet);\n    CCharacter* caster =')
    old='            bullet->SetX(p.m_nX[2]+bullet->GetAttackRandom()*p.m_nX[3]/RATE_MAX);'
    assert modified.count(old)==1
    modified=modified.replace(old,'            const INT64 attack=std::max<INT64>(0,bullet->GetX()-p.m_nX[0]);\n'
                                 '            bullet->SetX(p.m_nX[2]+(p.m_nX[1]>0?attack*p.m_nX[3]/p.m_nX[1]:0));')
    out=HERE/'next-version';out.mkdir(exist_ok=True)
    (out/'mage_skills.cpp').write_text(modified,encoding='utf8')
    (out/'mage_skills.h').write_bytes(header.read_bytes())
    (out/'mage_pet_strengthen.diff').write_text(''.join(difflib.unified_diff(text.splitlines(True),modified.splitlines(True),
                                                 fromfile='frozen/mage_skills.cpp',tofile='next-version/mage_skills.cpp')),encoding='utf8')
    report=dict(installed=False,requires_freeze_release=True,source_sha256=hashlib.sha256(cpp.read_bytes()).hexdigest(),
                next_sha256=hashlib.sha256((out/'mage_skills.cpp').read_bytes()).hexdigest(),
                scope='2741 Mage actual owned living registered same-scene charm pets >=3; current pet must be registered. Learned+bound passive only. Fix2559player coefficient: nativeGetAttackRandomisneverassignedandstays0; transformalreadyrolledNPCscaledattackbyplayer/NPCcoefficientratio. Existing BeforeDamage entry, no additional public hooks/ABI/HP mutation.',
                reconstruction='Native X1=2/2/3/5 against players, X2=3/3/6/9 ordinary targets interpreted as flat damage points before defense, not guessed percent. >=3 is explicit threshold interpretation.27411/27412visuals not synthesized.',
                ws_verified=False,gui_verified=False)
    (out/'manifest.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(out)

if __name__=='__main__':main()
