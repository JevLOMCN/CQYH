"""Generate full review-only integration against CURRENT shared source.

Never edits shared/frozen files, builds libraries, or installs runtime data.
"""
from pathlib import Path
import difflib,hashlib,json
HERE=Path(__file__).resolve().parent;REPO=HERE.parents[3]

def once(text,old,new):
    assert text.count(old)==1,('Expected unique current-source anchor',old,text.count(old))
    return text.replace(old,new)

def include(text):
    if '#include "mage_skills.h"' not in text:
        text=once(text,'#include "stdafx.h"','#include "stdafx.h"\n#include "mage_skills.h"')
    return text

def hook(text,anchor,line,before=False):
    if line.strip() in text:
        assert text.count(line.strip())==1,('Duplicate existing Mage hook',line)
        return text
    return once(text,anchor,(line+'\n'+anchor) if before else (anchor+'\n'+line))

def main():
    files={
        'Server/NewServer/src/gameworld/CMakeLists.txt':'cmake',
        'Server/NewServer/src/gameworld/attribute/char_modifier.cpp':'character',
        'Server/NewServer/src/gameworld/ai/bt_action.cpp':'ai',
        'Server/NewServer/src/gameworld/spell/spell_instance.cpp':'instance',
        'Server/NewServer/src/gameworld/spell/spell_bullet.cpp':'bullet',
        'Server/NewServer/src/gameworld/object/char_spell.cpp':'instant',
        'Server/NewServer/src/gameworld/object/missile.cpp':'field'}
    out=HERE/'lifecycle-version';review=out/'review';patch=[];hashes={}
    for name,kind in files.items():
        source=REPO/name;raw=source.read_bytes();hashes[name]=hashlib.sha256(raw).hexdigest()
        text=raw.decode('utf-8').replace('\r\n','\n');modified=text
        if kind=='cmake':
            if '    object/mage_skills.cpp' not in text:
                modified=once(modified,'    object/warrior_skills.cpp','    object/warrior_skills.cpp\n    object/mage_skills.cpp')
        elif kind=='ai':
            old='nPreferDistance = nChaseThreshold = pCtx->poChar->GetAIProcessor()->GetVariable(PET_AI_MAGE_PREFER_DISTANCE);'
            new='nPreferDistance = pCtx->poChar->GetAIProcessor()->GetVariable(PET_AI_MAGE_PREFER_DISTANCE);'
            if old in modified:modified=once(modified,old,new)
            else:assert new in modified
        else:
            modified=include(modified)
            if kind=='character':
                anchor='    if (family == 1541) return cqyh::rogue_dart::OnCast(caster,phase != 0);'
                modified=hook(modified,anchor,'    if (family == 2554 || family == 2557 || family == 2559) return cqyh::mage::OnCast(caster,family,phase);',before=True)
            elif kind=='instance':
                anchor='\tpInfo->CopyTo(this);';modified=hook(modified,anchor,'\tcqyh::mage::Prepare(poChar,this);')
                anchor='\tpoCaster->ApplyModifierTree(GetAttr(satOnCast), this);'
                modified=hook(modified,anchor,'\tcqyh::mage::Committed(poCaster,this);',before=True)
            elif kind=='bullet':
                anchor='cqyh::warrior::ResetBullet(this);';assert modified.count(anchor)==2
                if 'cqyh::mage::ResetBullet(this);' in modified:assert modified.count('cqyh::mage::ResetBullet(this);')==2
                else:modified=modified.replace(anchor,'cqyh::mage::ResetBullet(this);\n\t'+anchor)
                anchor='\t\tcqyh::warrior::BeforeDamage(this);'
                modified=hook(modified,anchor,'\t\tcqyh::mage::BeforeDamage(this);')
                anchor='\tcqyh::warrior::Resolved(this);'
                modified=hook(modified,anchor,'\tcqyh::mage::Resolved(this);')
                for obj in ('poSpell','poMissile'):
                    anchor='\t'+obj+'->AddBullet(this);'
                    modified=hook(modified,anchor,'\tcqyh::mage::CaptureBullet(this,'+obj+');',before=True)
            elif kind=='instant':
                start=modified.index('INT32 CCharacter::CastInstantSpell(')
                end=modified.index('\nINT32 CCharacter::',start+20)
                part=modified[start:end]
                part=hook(part,'\tCSpellInstance inst;','\tcqyh::mage::FieldSpellScope mageFieldScope;')
                anchor='\tLOG_PROCESS_ERROR_RET_CODE(nResult == errSuccess, errSpellUnknown);'
                pos=part.index('\tnResult = inst.Init(');point=part.index(anchor,pos)+len(anchor)
                if 'mageFieldScope.Bind(&inst,poFromObj);' not in part:
                    part=part[:point]+'\n\tmageFieldScope.Bind(&inst,poFromObj);'+part[point:]
                else:assert part.count('mageFieldScope.Bind(&inst,poFromObj);')==1
                modified=modified[:start]+part+modified[end:]
            elif kind=='field':
                anchor='\tm_ExtraSpellParam = *poSpell->GetExParam();'
                modified=hook(modified,anchor,'\tcqyh::mage::CaptureField(this,poSpell);')
                start=modified.index('BOOL CMissile::UnInit(void)');end=modified.index('BOOL CMissile::MainLoop(void)',start)
                part=modified[start:end]
                for val in ('TRUE','FALSE'):
                    anchor='\treturn '+val+';'
                    if val=='FALSE' and anchor not in part:continue
                    if 'cqyh::mage::ResetField(this);' not in part:
                        part=once(part,anchor,'\tcqyh::mage::ResetField(this);\n'+anchor)
                modified=modified[:start]+part+modified[end:]
        dest=review/name;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_text(modified,encoding='utf8')
        patch.extend(difflib.unified_diff(text.splitlines(True),modified.splitlines(True),fromfile='a/'+name,tofile='b/'+name))
    for name,expected in hashes.items():
        assert hashlib.sha256((REPO/name).read_bytes()).hexdigest()==expected,'Shared source changed during review generation'
    (out/'INTEGRATION_REVIEW.patch').write_text(''.join(patch),encoding='utf8')
    (out/'integration-inputs.json').write_text(json.dumps(dict(installed=False,requires_freeze_release=True,
            source_hashes=hashes,review_only=True,requires_module_replacement='lifecycle-version/mage_skills.h/.cpp',
            note='Full replacement review patch against current shared source; includes frozen base hooks and new field lifetimes. Not to be blindly combined with older PUBLIC_INTEGRATION.patch.'),indent=2),encoding='utf8')
    print(out/'INTEGRATION_REVIEW.patch')

if __name__=='__main__':main()
