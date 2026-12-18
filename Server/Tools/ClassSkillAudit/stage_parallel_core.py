"""Compose frozen first-batch Mage/Taoist data serially, never live tables."""
from pathlib import Path
import hashlib,importlib.util,json,shutil,subprocess,sys
from catalog import ROOT
from native_config import read_table

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    here=Path(__file__).resolve().parent
    out=Path(sys.argv[1]).resolve()
    assert out.is_relative_to(Path(r'D:\1.05\compat-audit-20261127'))
    out.mkdir(exist_ok=True)
    source=ROOT/'setting'
    names=('spell.txt','spell_var.txt','modifier_tree.mdf')
    inputs={n:sha(source/n) for n in names}
    spec=importlib.util.spec_from_file_location('mage_first_batch',here/'Mage/stage_mage_awakened.py')
    mage=importlib.util.module_from_spec(spec);spec.loader.exec_module(mage)
    mage.HERE=out/'mage';mage.HERE.mkdir(exist_ok=True)
    mage.main()
    first=mage.HERE/'awakened-candidate'
    shutil.copy2(source/'spell_var.txt',first/'spell_var.txt')
    mm=json.loads((first/'manifest.json').read_text(encoding='utf8'))
    sh,sr,_=read_table(source/'spell.txt')
    p='SpellCommonAttribute.'
    base={r[sh.index(p+'ID')]:dict(zip(sh,r)) for r in sr if len(r)>=len(sh) and r[sh.index(p+'RuneSlotID')]=='0'}
    already=base['3019'][p+'OnCast'] not in ('','0')
    if already:
        # A user may have handed the online lease to Taoist independently.
        # Preserve that newer baseline rather than append the same core twice.
        for sid,field in (('3019','OnCast'),('3020','OnExCast5'),('3021','OnExCast1'),('3028','OnExCast2'),('30280','OnCast')):
            assert int(base[sid][p+field])>0,('Partial Taoist core: manual review required',sid,field)
        for name in names:shutil.copy2(first/name,out/name)
        tm={'changes':[],'nodes':[],'taoist_core_already_present':True}
    else:
        subprocess.run([sys.executable,str(here/'Taoist/stage_core.py'),'--setting',str(first),'--output',str(out)],check=True)
        tm=json.loads((out/'manifest.json').read_text(encoding='utf8'))
    assert inputs=={n:sha(source/n) for n in names},'Runtime changed during composition'
    assert (out/'modifier_tree.mdf').read_bytes()[12:12+len((source/'modifier_tree.mdf').read_bytes())-12]==(source/'modifier_tree.mdf').read_bytes()[12:]
    # Both generators must leave every other skill row intact, including the
    # newly repaired archer cast-phase projectile and all Warrior variants.
    h,old,_=read_table(source/'spell.txt');hh,new,_=read_table(out/'spell.txt');assert h==hh and len(old)==len(new)
    allowed={'2552','2553','2555','3019','3020','3021','3028','30280'}
    sid=h.index('SpellCommonAttribute.ID')
    for a,b in zip(old,new):
        if len(a)<len(h) or a[sid] not in allowed:assert a==b,'Foreign skill changed'
    tm.update(input_hashes=inputs,changes=mm['changes']+tm['changes'],nodes=mm['nodes']+tm['nodes'],
              requires_public_integration=True,staged_only=True,
              scope='First batch only: Mage2552/2553 and2555 quarantine; Taoist3019/3028/30280/3020/3021. No moon/shield/elements/starfall integration.',
              composition='Mage appended to latest runtime; Taoist appended only if not already integrated. Original records and foreign skill rows preserved.')
    (out/'manifest.json').write_text(json.dumps(tm,ensure_ascii=False,indent=2),encoding='utf8')
    subprocess.run([sys.executable,str(here/'validate_candidate.py'),str(out)],check=True)
    print(json.dumps({'candidate':str(out),'input_hashes':inputs,'appended_nodes':len(tm['nodes']),'public_applied':False,'ws_verified':False}))
if __name__=='__main__':main()
