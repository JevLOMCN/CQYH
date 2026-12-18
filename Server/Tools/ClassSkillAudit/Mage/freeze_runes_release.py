"""Record this chat's immutable handoff inputs. Does not install or authorize WS."""
from pathlib import Path
import hashlib,json,subprocess
from datetime import datetime,timezone
HERE=Path(__file__).resolve().parent


def main():
    version=HERE/'runes-version'
    inputs=version/'integration-inputs.json'
    data=json.loads(inputs.read_text(encoding='utf8'))
    data['requires_module_replacement']='runes-version/mage_skills.h/.cpp'
    data['note']='Same lifecycle hooks, complete rune module replacement required; full patch not additive to old PUBLIC patch'
    inputs.write_text(json.dumps(data,indent=2),encoding='utf8')
    names=['runes-version/mage_skills.h','runes-version/mage_skills.cpp',
           'runes-version/INTEGRATION_REVIEW.patch','runes-version/manifest.json',
           'runes-version/integration-inputs.json','prepare_element_runes.py',
           'prepare_passive_lifecycle.py','prepare_pet_strengthen.py',
           'prepare_lifecycle_integration.py','rebase_candidates.py','verify_isolation.py']
    names.extend(p.name for p in HERE.glob('stage_mage_*.py'))
    sha={n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in sorted(set(names))}
    report=dict(frozen=True,freeze_scope='Mage chat own release inputs only; primary coordinator may integrate after explicit window',
                generated_utc=datetime.now(timezone.utc).isoformat(),
                branch=subprocess.check_output(['git','branch','--show-current'],cwd=HERE,text=True).strip(),
                head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=HERE,text=True).strip(),
                files_sha256=sha,latest_rebase=json.loads((HERE/'LATEST_REBASE.json').read_text(encoding='utf8')),
                native_rune_test=json.loads((HERE/'native-tests/element_runes-result.json').read_text()),
                native_lifecycle_test=json.loads((HERE/'native-tests/passive_lifecycle-result.json').read_text()),
                installed=False,ws_verified=False,gui_verified=False,
                note='Do not edit these inputs during coordinator integration. Original frozen common-path module and PUBLIC patch remain untouched. Ice188ms is reconstructed; real WS acceptance pending.')
    (HERE/'RUNES_INTEGRATION_FREEZE.json').write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')
    print(json.dumps(dict(frozen=True,files=len(sha),module_sha256=sha['runes-version/mage_skills.cpp'],ws_verified=False)))


if __name__=='__main__':main()
