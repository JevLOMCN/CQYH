"""Prepared, SHA-checked core deployment. Lifecycle stays explicit outside."""
from pathlib import Path
import argparse,hashlib,json,shutil,time
BASE=Path(__file__).resolve().parent;RUNTIME=Path(r'D:/1.05/server-runtime-ws');SETTING=RUNTIME/'bin/commonconfig/setting';EXE=RUNTIME/'bin/gameserver/gameserver64_d.exe'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser();p.add_argument('action',choices=['prepare','apply','rollback']);p.add_argument('--candidate',type=Path);p.add_argument('--binary',type=Path);p.add_argument('--manifest',type=Path);p.add_argument('--binary-only',action='store_true');a=p.parse_args()
    names=['spell.txt','spell_var.txt','modifier_tree.mdf']
    if a.action=='prepare':
        assert a.binary and (a.candidate or a.binary_only)
        m=json.loads((a.candidate/'manifest.json').read_text(encoding='utf-8')) if a.candidate else {'input_hashes':{}}
        if a.binary_only:names=[]
        if 'final_setting' in m:
            a.candidate=Path(m['final_setting'])
            names=[n for n,digest in m['output_hashes'].items() if digest!=m['input_hashes'].get(n)]
        assert all((sha(SETTING/n) if (SETTING/n).exists() else None)==m['input_hashes'].get(n) for n in names),'Baseline changed; regenerate'
        backup=BASE/('deployment-core-'+time.strftime('%Y%m%d-%H%M%S'));backup.mkdir()
        files=[(SETTING/n,a.candidate/n) for n in names]+[(EXE,a.binary)]
        records=[]
        for i,(target,source) in enumerate(files):
            saved=backup/(str(i)+'-'+target.name) if target.exists() else None
            if saved:
                shutil.copy2(target,saved);assert sha(target)==sha(saved)
            records.append({'target':str(target),'source':str(source.resolve()),'backup':str(saved.resolve()) if saved else None,'before_sha256':sha(saved) if saved else None,'candidate_sha256':sha(source)})
        result={'records':records,'status':'prepared','ws_verified':False,'gui_verified':False,'gate_unchanged':True}
        out=backup/'manifest.json';out.write_text(json.dumps(result,indent=2),encoding='utf-8');print(out);return
    assert a.manifest
    m=json.loads(a.manifest.read_text(encoding='utf-8'))
    # Caller must first use normal ws_runtime stop and observe GS exit.
    for r in m['records']:
        if a.action=='rollback' and r['backup'] is None:
            target=Path(r['target']);assert target.parent.resolve()==SETTING.resolve() and sha(target)==r['candidate_sha256'];continue
        target=Path(r['target']);source=Path(r['source'] if a.action=='apply' else r['backup'])
        expected=r['candidate_sha256'] if a.action=='apply' else r['before_sha256'];assert sha(source)==expected
        if a.action=='apply':assert (sha(target) if target.exists() else None)==r['before_sha256'],'Online target changed after backup'
    for r in m['records']:
        if a.action=='rollback' and r['backup'] is None:
            Path(r['target']).unlink();continue
        source=Path(r['source'] if a.action=='apply' else r['backup']);target=Path(r['target']);shutil.copy2(source,target);assert sha(target)==sha(source)
    m['status']='applied-awaiting-ready' if a.action=='apply' else 'restored-awaiting-ready';a.manifest.write_text(json.dumps(m,indent=2),encoding='utf-8');print(m['status'])
if __name__=='__main__':main()
