"""Read-only readiness refresh; never authorizes integration or writes runtime."""
import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[3]
RUNTIME = Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting')


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text(encoding='utf-8-sig'))


def main():
    destination = HERE / 'READY_FOR_NEXT_INTEGRATION.json'
    report = read(destination)
    frozen = report['original_frozen_sha256']
    report['frozen_source_unchanged'] = all(sha(p) == h for p, h in frozen.items())
    version = HERE / 'runes-version'
    report['module_cpp'] = str(version / 'mage_skills.cpp')
    report['module_header'] = str(version / 'mage_skills.h')
    report['full_review_patch'] = str(version / 'INTEGRATION_REVIEW.patch')
    report['replacement_sha256'] = {n: sha(version / n) for n in (
        'mage_skills.cpp', 'mage_skills.h', 'INTEGRATION_REVIEW.patch')}
    inputs = read(version / 'integration-inputs.json')['source_hashes']
    report['review_shared_source_drift'] = [p for p, h in inputs.items() if sha(REPO / p) != h]
    rebase = read(HERE / 'LATEST_REBASE.json')
    report['current_rebase'] = rebase
    report['runtime_baseline_drift'] = [p for p, h in rebase['baseline_hashes'].items()
                                        if sha(RUNTIME / p) != h]
    for field, name in [('native_lifecycle_test', 'passive_lifecycle-result.json'),
                        ('native_player_formula_test', 'result.json')]:
        report[field] = read(HERE / 'native-tests' / name)
    report['integration_idempotence'] = read(HERE / 'integration-idempotence/result.json')
    report['native_element_routes_test'] = read(HERE / 'native-tests/element_routes-result.json')
    report['reference_element_routes_audit'] = read(HERE / 'element-route-audit.json')
    report['native_element_runes_test'] = read(HERE / 'native-tests/element_runes-result.json')
    report['ready_for_review'] = (report['frozen_source_unchanged']
        and not report['review_shared_source_drift'] and not report['runtime_baseline_drift']
        and all(report[key]['success'] for key in (
            'native_lifecycle_test', 'native_player_formula_test', 'integration_idempotence',
            'native_element_routes_test', 'reference_element_routes_audit', 'native_element_runes_test')))
    report['remaining'] = ['2557magicaccuracy lacks authoritative numeric data',
        '2559 enhanced linkage remains outstanding', '2555/2556 authoritative gameplay pending',
        'Real WS rune damage/timer/expiry/rollback/ownership acceptance outstanding; ice188ms is reconstructed']
    report['installed'] = report['ws_verified'] = report['gui_verified'] = False
    destination.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
    blocks_path = HERE / 'DEPLOYMENT_BLOCKS.json'
    blocks = read(blocks_path)
    blocks['replacement_source'] = str(version / 'mage_skills.cpp')
    blocks['replacement_sha256'] = sha(version / 'mage_skills.cpp')
    blocks['replacement_header'] = str(version / 'mage_skills.h')
    blocks['replacement_full_patch'] = str(version / 'INTEGRATION_REVIEW.patch')
    blocks['replacement_state'] = 'Independent lifecycle version; requires freeze release and explicit coordinated build/deployment window'
    blocks_path.write_text(json.dumps(blocks, indent=2, ensure_ascii=False), encoding='utf-8')
    print(json.dumps({k: report[k] for k in (
        'ready_for_review', 'frozen_source_unchanged', 'review_shared_source_drift',
        'runtime_baseline_drift', 'installed', 'ws_verified')}, ensure_ascii=False))
    if not report['ready_for_review']:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
