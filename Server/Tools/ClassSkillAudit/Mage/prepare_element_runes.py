"""Prepare independent complete rune implementation; never alter frozen modules."""
from pathlib import Path
import hashlib,json

HERE=Path(__file__).resolve().parent

RESOLVE=r'''
void ResolveElementRune(CBullet* bullet)
{
    if(!bullet || bullet->GetTargetHpChangeValue()>=0)return;
    auto found=BulletRates().find(bullet);
    if(found==BulletRates().end())return;
    const auto rate=found->second;
    if(rate.rune!=1 && rate.rune!=3)return;
    if(ElementBullet(bullet->GetSpellID())!=rate.element)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    if(!Mage(owner) || !target || target->IsDead())return;
    const int id=rate.rune==1?25521:25533;
    ExtraParam params={};
    // Fire reference rank base6/9/12/15; client schedule first2s, then2s,10s.
    // Ice slow magnitude3nativeframes is a disclosed reconstruction (188ms).
    params.m_nX[0]=rate.rune==1?6+3*std::clamp(rate.rank,0,3):188;
    if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(id))
        target->AppendAura(aura,owner,owner->GetObjID(),&params,
                           CONVERT_TIME(rate.rune==1?10000:1500),1,2558,rate.rank);
}
'''


def main():
    source=HERE/'lifecycle-version';out=HERE/'runes-version';out.mkdir(exist_ok=True)
    cpp=(source/'mage_skills.cpp').read_text(encoding='utf8')
    cpp=cpp.replace("    // The selected element's special effect is still pending; never fake it as base.",
                    '    // Selected elements use rune snapshots; other elements retain the ordinary route.')
    cpp=cpp.replace('struct ElementRate { int element,rate; UINT32 frame; };',
                    'struct ElementRate { int element,rate; UINT32 frame; int rune=0,rank=0; };')
    cpp=cpp.replace('    const bool ordinary=OrdinaryElementRoute(passive->GetRuneSlot(),element);',
                    '    const bool ordinary=OrdinaryElementRoute(passive->GetRuneSlot(),element);\n    const int activeRune=ordinary?0:passive->GetRuneSlot();')
    old='    const int visuals[][3]={{25583,25584,25585},{25586,25587,25588},{25589,25510,25511}};'
    assert cpp.count(old)==1
    cpp=cpp.replace(old,'''    const int visuals[][3]={{25583,25584,25585},{25586,25587,25588},{25589,25510,25511},
                            {25512,25513,25514},{25515,25516,25517},{25518,25519,25520}};
    const int visualGroup=ordinary?element:element+3;''')
    old='''    // Switching to an unresolved special route still clears ordinary counters.
    // Otherwise returning to the previous element could consume a stale third layer.
    if(!ordinary)return;'''
    assert cpp.count(old)==1
    cpp=cpp.replace(old,'')
    old='rates[{owner->GetObjID(),spell->GetSpellSerial()}]={element,std::clamp(passive->GetExParam()->m_nX[0],10000,100000),now};'
    assert cpp.count(old)==1
    cpp=cpp.replace(old,'''rates[{owner->GetObjID(),spell->GetSpellSerial()}]={element,std::clamp(passive->GetExParam()->m_nX[0],10000,100000),now,activeRune,passive->GetLevel()};
        if(activeRune==2)
        {
            ExtraParam boost={};boost.m_nX[0]=10;
            // Snapshot native Char1 adds max-magic, with ordinary expiry rollback.
            State(owner,25525,boost,10000,passive->GetLevel(),1,2558);
        }''')
    cpp=cpp.replace('visuals[element][count-1]','visuals[visualGroup][count-1]')
    anchor='void Resolved(CBullet* bullet)\n{'
    assert cpp.count(anchor)==1
    cpp=cpp.replace(anchor,RESOLVE+'\n'+anchor+'\n    ResolveElementRune(bullet);')
    (out/'mage_skills.cpp').write_text(cpp,encoding='utf8')
    (out/'mage_skills.h').write_bytes((source/'mage_skills.h').read_bytes())
    report=dict(installed=False,requires_freeze_release=True,requires_public_integration=True,
                source_sha256=hashlib.sha256((out/'mage_skills.cpp').read_bytes()).hexdigest(),
                header_sha256=hashlib.sha256((out/'mage_skills.h').read_bytes()).hexdigest(),
                parent_manifest=json.loads((source/'manifest.json').read_text(encoding='utf8')),
                timing='Three successful same-element casts ready; fourth consumes nativeX1 bonus and rune. Fire/ice only after realHPdamage; lightning boosts caster maxmagic10 for10s at committed fourthcast. Snapshot rune/rank travels field/bullet lifetimes.',
                reconstructed=['Ice speed slow188ms=3nativeframes; reference lacks magnitude',
                               'NativeX1 rank1.1/1.4/1.7/2.0 retained, reference1.2/1.3/1.4/1.5 differs',
                               'Fire WS first2s vs reference1s; retain WS10s/2s interval'],
                ws_verified=False,gui_verified=False)
    (out/'manifest.json').write_text(json.dumps(report,indent=2),encoding='utf8');print(out)


if __name__=='__main__':main()
