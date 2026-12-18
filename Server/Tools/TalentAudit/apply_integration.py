"""Apply the reviewed patch only after the shared-source window is released."""
from pathlib import Path
import argparse,hashlib,json,subprocess,shutil
ap=argparse.ArgumentParser();ap.add_argument('integration',type=Path);ap.add_argument('--shared-window-confirmed',action='store_true');a=ap.parse_args();assert a.shared_window_confirmed
repo=Path(__file__).resolve().parents[3];candidate=Path(__file__).resolve().parent/'candidate';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert subprocess.check_output(['git','branch','--show-current'],cwd=repo,text=True).strip()=='codex/ws-sync-105'
inputs=json.loads((a.integration/'public-inputs.json').read_text(encoding='utf-8'))
for row in inputs:assert sha(repo/row['file'])==row['before_sha256'],('Shared source changed; regenerate and review',row['file'])
files=[]
for name in ('ws_talent_runtime.h','ws_talent_policy.h','ws_talent_data.inc','ws_talent_effect_policy.h','ws_talent_effect_data.inc'):files.append((candidate/name,repo/'Server/NewServer/inc/gameworld'/name))
for name,folder in [('ws_talent_runtime.cpp','object'),('ws_talent_handler.cpp','message')]:files.append((candidate/name,repo/'Server/NewServer/src/gameworld'/folder/name))
for name in ('ws_talent_protocol.h','ws_talent_protocol.cpp'):files.append((candidate/name,repo/'Server/NewServer/src/gateserver'/name))
for source,target in files:
 assert source.is_file(),source
 assert not target.exists(),('Unexpected existing module; do not overwrite',target)
patch=a.integration/'public-integration.patch'
subprocess.run(['git','apply','--ignore-space-change','--check',str(patch)],cwd=repo,check=True)
subprocess.run(['git','apply','--ignore-space-change',str(patch)],cwd=repo,check=True)
for source,target in files:shutil.copy2(source,target)
result=dict(shared_window_confirmed=True,head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=repo,text=True).strip(),modified=[dict(file=r['file'],before=r['before_sha256'],after=sha(repo/r['file'])) for r in inputs],added=[dict(file=str(target.relative_to(repo)),sha256=sha(target)) for _,target in files],built=False,deployed=False)
(a.integration/'applied.json').write_text(json.dumps(result,indent=2),encoding='utf-8');print(json.dumps({'public_files_modified':len(inputs),'new_files':len(files),'built':False,'deployed':False}))
