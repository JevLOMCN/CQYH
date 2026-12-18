"""Serial regeneration into a NEW Mage directory against current runtime tables.

Does not overwrite frozen historical artifacts or runtime tables. Refuses a
baseline changing during generation. Not an installation or online tool.
"""
from pathlib import Path
from datetime import datetime
from zoneinfo import ZoneInfo
import hashlib,importlib.util,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import ROOT

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path)
    result=importlib.util.module_from_spec(spec);spec.loader.exec_module(result)
    return result

def main():
    names=('spell.txt','spell_var.txt','aura.txt','missile.txt','modifier_tree.mdf')
    setting=ROOT/'setting'
    stamp=datetime.now(ZoneInfo('Asia/Shanghai')).strftime('%Y%m%d-%H%M%S')
    out=HERE/('rebased-'+stamp);out.mkdir()
    # Generators repeatedly read their input. Give all stages one immutable copy
    # rather than rereading a live MDF between allocations and manifest hashing.
    baseline=out/'baseline'/'setting';baseline.mkdir(parents=True)
    try:
        for name in names:(baseline/name).write_bytes((setting/name).read_bytes())
        before={n:sha(baseline/n) for n in names}
        if before!={n:sha(setting/n) for n in names}:
            raise RuntimeError('Runtime changed while capturing baseline')
    except (OSError,RuntimeError) as error:
        (out/'BASELINE_UNAVAILABLE.json').write_text(json.dumps(dict(success=False,deploy_blocked=True,error=str(error),runtime_written=False),indent=2),encoding='utf8')
        raise
    stages=[('stage_mage_awakened','awakened-candidate'),('stage_mage_basic_fireball','basic-fireball-candidate'),
            ('stage_mage_support','support-candidate'),('stage_mage_arcana','arcana-candidate'),
            ('stage_mage_elements','elements-candidate'),('stage_mage_starfall','starfall-candidate'),
            ('stage_mage_void','void-candidate'),('stage_mage_element_runes','element-runes-candidate')]
    previous=None;tools={}
    for name,directory in stages:
        path=HERE/(name+'.py');tools[path.name]=sha(path)
        generator=module('mage_rebase_'+name,path);generator.HERE=out;generator.ROOT=baseline.parent
        sys.argv=[name]+([str(previous)] if previous else [])
        generator.main();previous=out/directory
    after={n:sha(setting/n) for n in names}
    if before!=after:
        (out/'BASELINE_CHANGED.json').write_text(json.dumps(dict(success=False,deploy_blocked=True,before=before,after=after),indent=2),encoding='utf8')
        raise RuntimeError('Runtime baseline changed during generation; candidate is blocked')
    validator=module('mage_rebase_validate',HERE.parent/'validate_candidate.py')
    sys.argv=['validate_candidate',str(previous)];assert validator.main()==0
    isolation=module('mage_rebase_isolation',HERE/'verify_isolation.py')
    isolation.ROOT=baseline.parent
    sys.argv=['verify_isolation',str(previous)];isolation.main()
    report=dict(success=True,runtime_written=False,baseline_hashes=before,generators=tools,
                final_candidate=str(previous),source_requires_integration=str(HERE/'runes-version'),
                requires_freeze_release=True,ws_verified=False,gui_verified=False,
                note='Preserves current deployed Taoist/Warrior/Archer rows and old MDF nodes. Requires corrected lifecycle-version module and its reviewed integration; old frozen player formula remains blocked. Regenerate again if runtime hashes change before deployment.')
    (out/'REBASE_REPORT.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    (HERE/'LATEST_REBASE.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(json.dumps(dict(success=True,final_candidate=str(previous),runtime_written=False)))

if __name__=='__main__':main()
