"""Freeze a reviewable isolated source/config bundle; no live module writes."""
from pathlib import Path
import json,hashlib,difflib,argparse
BASE=Path(__file__).resolve().parent;REPO=BASE.parents[3]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,required=True);a=p.parse_args()
 source=REPO/'Server/NewServer/src/gameworld/object/taoist_skills.cpp';new=BASE/'domain-runes-version/taoist_skills.cpp'
 syntax=json.loads((BASE/'isolated-domain-runes/result.json').read_text(encoding='utf-8'));policy=json.loads((BASE/'isolated-domain-policy/result.json').read_text(encoding='utf-8'))
 assert syntax['success'] and policy['success'] and syntax['source_sha256']==sha(new)
 candidate=json.loads((a.candidate/'manifest.json').read_text(encoding='utf-8'));assert candidate['ready_for_window_review']
 patch=BASE/'PUBLIC_REMAINING_INTEGRATION.patch';label='Server/NewServer/src/gameworld/object/taoist_skills.cpp'
 original=source.read_bytes().decode('utf-8');replacement=new.read_text(encoding='utf-8')
 if '\r\n' in original:replacement=replacement.replace('\n','\r\n')
 patch.write_bytes(''.join(difflib.unified_diff(original.splitlines(True),replacement.splitlines(True),fromfile='a/'+label,tofile='b/'+label)).encode('utf-8'))
 files=[new,patch,BASE/'domain_runes_impl.inc',BASE/'domain_runes_policy.inc',BASE/'stage_domain_runes.py',BASE/'stage_3108_acquisition.py',BASE/'build_remaining_candidate.py',BASE/'prepare_domain_runes_version.py',BASE/'probe_remaining.py',BASE/'test_domain_runes_policy.cpp',BASE/'run_domain_policy_test.py',BASE/'freeze_remaining.py']
 report={'ready_for_window_review':True,'public_source_unchanged_sha256':sha(source),'files':{str(x):sha(x) for x in files},'candidate_manifest':str((a.candidate/'manifest.json').resolve()),'candidate_manifest_sha256':sha(a.candidate/'manifest.json'),'candidate_input_sha256':candidate['input_sha256'],'requires_latest_baseline_regeneration':True,'public_integration':'Replace only frozen Taoist module by reviewed patch; existing header/CMake/three native damage hooks already integrated. No Gate or other public cpp changes needed.','user_minimal3108_authorized':True,'minimal3108':[1,2,3,4],'shared_build':False,'deployed':False,'ws_verified':False,'gui_verified':False}
 (BASE/'REMAINING_INTEGRATION_FREEZE.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps({'source':sha(new),'candidate_nodes':candidate['mdf_after'],'files':len(files)}))
if __name__=='__main__':main()
