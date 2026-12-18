"""Join authoritative C# monster families by exact template ID, never species/name."""
from pathlib import Path
import json,re,hashlib
from native_config import read_table
from catalog import ROOT
REFERENCE=Path(r'D:\TLCY\天龙传永\游戏数据\Database\System\Npc数据\怪物数据')
def stage(out):
    families={}; sources={}
    for path in sorted(p for p in REFERENCE.rglob('*') if p.suffix in ('.json','.txt')):
        text=path.read_text(encoding='utf-8-sig')
        # Some human-shaped reference records contain C#-accepted comments.
        # Read only these two numeric top-level properties; no name inference.
        ids=re.findall(r'^\s*"怪物编号"\s*:\s*(\d+)',text,re.M)
        if not ids:continue
        fs=re.findall(r'^\s*"怪物分类"\s*:\s*(\d+)',text,re.M)
        assert len(ids)==1 and len(fs)<=1,path
        ident=int(ids[0]);family=int(fs[0]) if fs else 0
        assert 0<=family<=6,(path,family)
        assert ident not in families or families[ident]==family,(ident,path,sources.get(ident))
        families[ident]=family;sources[ident]=str(path)
    assert families,'No authoritative monster records'
    h,rs,e=read_table(ROOT/'setting/npc.txt');matched=[];missing=[]
    for row in rs:
        if len(row)<len(h):continue
        raw=row[h.index('TemplateID')]
        if not raw.isdigit() or int(raw)==0:continue
        ident=int(raw)
        if ident in families:matched.append((ident,families[ident]))
        else:missing.append(ident)
    assert len(matched)>100,'Unexpectedly sparse exact-ID join'
    assert {1,4,5}<={f for _,f in matched},('Missing explicit reference categories',sorted({f for _,f in matched}))
    (out/'class_skill_monsters.txt').write_text('TemplateID\tFamily\n'+''.join(f'{i}\t{f}\n' for i,f in matched),encoding='ascii')
    return {'reference':str(REFERENCE),'reference_records':len(families),'exact_id_matches':len(matched),'unmatched_native_ids':missing,'reference_categories_missing':sorted(set(range(7))-set(families.values())),
        'mapping':{str(i):{'family':f,'source':sources[i]} for i,f in matched},
        'basis':'C# monster family enum0..6 is independent of native SpeciesType; exact IDs only. Unmatched NPCs receive no inferred family.'}
