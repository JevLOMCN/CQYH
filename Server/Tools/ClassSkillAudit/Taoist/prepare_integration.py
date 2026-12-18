"""Generate reviewable unified public diff without editing public files."""
from pathlib import Path
import difflib
BASE=Path(__file__).resolve().parent
REPO=BASE.parents[3]
def main():
    changes=[('Server/NewServer/src/gameworld/CMakeLists.txt','    object/warrior_skills.cpp','    object/warrior_skills.cpp\n    object/taoist_skills.cpp'),('Server/NewServer/src/gameworld/attribute/char_modifier.cpp','#include "warrior_skills.h"','#include "warrior_skills.h"\n#include "taoist_skills.h"'),('Server/NewServer/src/gameworld/attribute/char_modifier.cpp','    if (family == 1541)','    if (family == 3019)return cqyh::taoist::OnCast(caster,family,phase);\n    if (family == 1541)')]
    originals={};modified={}
    for rel,needle,replacement in changes:
        old=modified.get(rel,(REPO/rel).read_text(encoding='utf-8-sig'))
        originals.setdefault(rel,old)
        assert old.count(needle)==1,(rel,needle)
        modified[rel]=old.replace(needle,replacement)
    patch=''.join(''.join(difflib.unified_diff(originals[r].splitlines(True),s.splitlines(True),fromfile='a/'+r,tofile='b/'+r)) for r,s in modified.items())
    (BASE/'PUBLIC_INTEGRATION.patch').write_text(patch,encoding='utf-8')
    print('Prepared public patch; public files unchanged')
if __name__=='__main__':main()
