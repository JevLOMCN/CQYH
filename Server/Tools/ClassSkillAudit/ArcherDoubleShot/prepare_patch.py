"""Produce minimal review copies; never write shared sources/runtime."""
from pathlib import Path
import difflib,hashlib,json
HERE=Path(__file__).resolve().parent
REPO=HERE.parents[3]


def once(text,old,new):
    assert text.count(old)==1,old
    return text.replace(old,new)


def main():
    paths=['Server/NewServer/src/gameworld/CMakeLists.txt',
           'Server/NewServer/src/gameworld/attribute/bullet_modifier.cpp',
           'Server/NewServer/src/gameworld/object/char_spell.cpp',
           'Server/NewServer/src/gameworld/object/character.cpp']
    before={name:hashlib.sha256((REPO/name).read_bytes()).hexdigest() for name in paths}
    patch=[]
    for name in paths:
        old=(REPO/name).read_bytes().decode('utf8').replace('\r\n','\n');new=old
        if name.endswith('CMakeLists.txt'):
            new=once(new,'add_library(gameworld STATIC\n','add_library(gameworld STATIC\n    object/archer_double_shot.cpp\n')
        else:
            new=once(new,'#include "stdafx.h"','#include "stdafx.h"\n#include "archer_double_shot.h"')
            if name.endswith('bullet_modifier.cpp'):
                start=new.index('INT32 ModifierBullet_012(');end=new.index('INT32 ModifierBullet_013(',start)
                part=new[start:end]
                anchor='    nRetCode = caster->CastInstantSpell(caster, poSpell, target, target->GetX(), target->GetY(), target->GetZ());'
                part=once(part,anchor,'    if(cqyh::archer_double_shot::TryQueue(poBullet,poSpell))return mrcTrue;\n'+anchor)
                new=new[:start]+part+new[end:]
            elif name.endswith('char_spell.cpp'):
                anchor='void CCharacter::_UpdateSpell(void)\n{'
                new=once(new,anchor,anchor+'\n    cqyh::archer_double_shot::Tick(this);')
            else:
                anchor='BOOL CCharacter::UnInit(void)\n{'
                new=once(new,anchor,anchor+'\n    cqyh::archer_double_shot::Cancel(this);')
        dest=HERE/'review'/name;dest.parent.mkdir(parents=True,exist_ok=True)
        dest.write_text(new,encoding='utf8')
        patch.extend(difflib.unified_diff(old.splitlines(True),new.splitlines(True),fromfile='a/'+name,tofile='b/'+name))
    assert before=={n:hashlib.sha256((REPO/n).read_bytes()).hexdigest() for n in paths},'Shared inputs changed during review'
    (HERE/'PUBLIC_INTEGRATION.patch').write_text(''.join(patch),encoding='utf8')
    new_files={'archer_double_shot.h':'Server/NewServer/inc/gameworld/archer_double_shot.h',
               'double_shot_policy.h':'Server/NewServer/inc/gameworld/double_shot_policy.h',
               'archer_double_shot.cpp':'Server/NewServer/src/gameworld/object/archer_double_shot.cpp'}
    complete=list(patch)
    for source,target in new_files.items():
        assert not (REPO/target).exists(),('New module already installed; rebase required',target)
        complete.extend(difflib.unified_diff([], (HERE/source).read_text(encoding='utf8').splitlines(True),
                         fromfile='/dev/null',tofile='b/'+target))
    (HERE/'FULL_REPAIR.patch').write_text(''.join(complete),encoding='utf8')
    report=dict(shared_sources_written=False,runtime_written=False,installed=False,
        shared_input_sha256=before,review_patch_sha256=hashlib.sha256((HERE/'PUBLIC_INTEGRATION.patch').read_bytes()).hexdigest(),
        new_files=new_files,
        full_patch_sha256=hashlib.sha256((HERE/'FULL_REPAIR.patch').read_bytes()).hexdigest(),
        requested_delay_ms=50,native_delay_frames=1,native_frame_duration_ms=62.5,
        ws_verified=False,gui_verified=False)
    (HERE/'INTEGRATION.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(json.dumps(dict(prepared=True,shared_sources_written=False)))


if __name__=='__main__':main()
