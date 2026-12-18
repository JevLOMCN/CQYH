"""Emit only the three public modifier integration changes for review."""
from pathlib import Path
import difflib
BASE=Path(__file__).resolve().parent;REPO=BASE.parents[3];name='Server/NewServer/src/gameworld/attribute/char_modifier.cpp'
after=(REPO/name).read_text(encoding='utf-8');call='    cqyh::taoist::EnhanceCorePet(poMaster,poPet,true);'
assert after.count(call)==2
before=after.replace(call,'    // refresh')
current='return cqyh::taoist::CanSummonCore(poRole,poRole->GetPendingSpell()->GetID(),nParam1)?mrcTrue:mrcFalse;'
assert before.count(current)==1
before=before.replace(current,'return cqyh::taoist::CorePetCount(poRole)<nParam1?mrcTrue:mrcFalse;')
patch=''.join(difflib.unified_diff(before.splitlines(True),after.splitlines(True),fromfile='a/'+name,tofile='b/'+name))
(BASE/'PUBLIC_DOMAIN_INTEGRATION.patch').write_text(patch,encoding='utf-8')
print('Written three scoped public integration hunks; module/header are owned files.')
