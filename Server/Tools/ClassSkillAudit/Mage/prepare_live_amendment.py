"""Do not edit frozen rune inputs: prepare a separate learned-passive fix."""
from pathlib import Path
import hashlib,json,difflib
HERE=Path(__file__).resolve().parent


def main():
    source=HERE/'runes-version';out=HERE/'live-amendment';out.mkdir(exist_ok=True)
    old=(source/'mage_skills.cpp').read_text(encoding='utf8')
    guard='CSpellSet* set=owner->GetSpellBook().GetSpellSet(2558);\n    if(!set || set->GetLevel()<0 || set->GetEquipSlot()<qssPassiveBegin || set->GetEquipSlot()>=qssPassiveEnd)return;'
    assert old.count(guard)==1
    new=old.replace(guard,'''CSpellSet* set=owner->GetSpellBook().GetSpellSet(2558);
    // Actual WS2558 is learned-passive: no normal WS passive-slot binding exists.
    if(!set || set->GetLevel()<0)return;''')
    (out/'mage_skills.cpp').write_text(new,encoding='utf8')
    (out/'mage_skills.h').write_bytes((source/'mage_skills.h').read_bytes())
    (out/'LEARNED_PASSIVE.patch').write_text(''.join(difflib.unified_diff(old.splitlines(True),new.splitlines(True),
        fromfile='runes-version/mage_skills.cpp',tofile='live-amendment/mage_skills.cpp')),encoding='utf8')
    report=dict(blocked_frozen_version='runes-version',requires_module_cpp=str(out/'mage_skills.cpp'),
        requires_module_header=str(out/'mage_skills.h'),common_hooks_unchanged=True,
        cpp_sha256=hashlib.sha256((out/'mage_skills.cpp').read_bytes()).hexdigest(),
        header_sha256=hashlib.sha256((out/'mage_skills.h').read_bytes()).hexdigest(),
        evidence=['actualWSspell_var2558 MainSpeciality learned passive, no action-bar requirement',
                  'native2558 OnLearn0/OnEquip0; CRole::LearnSpell does not EquipSpell',
                  'WS39 DecodeUiInbound only accepts active UI slots8+'],
        frozen_inputs_unchanged=True,installed=False,ws_verified=False,gui_verified=False)
    (HERE/'RUNE_LIVE_PRECHECK_BLOCK.json').write_text(json.dumps(report,indent=2),encoding='utf8');print(json.dumps(report))


if __name__=='__main__':main()
