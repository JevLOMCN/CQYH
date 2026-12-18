"""Serial, hash-guarded candidate composition, never writes runtime tables."""
from pathlib import Path
import argparse,subprocess,sys,json,hashlib,shutil,struct,collections
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from native_config import read_table
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,default=Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting'));p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir()
 names=['spell.txt','spell_var.txt','spell_progress.txt','rune.txt','modifier_tree.mdf','aura.txt','npc.txt','pet.txt','new_ai.txt','taoist_moon.txt','taoist_domain.txt']
 snapshot=a.output/'baseline';snapshot.mkdir();hashes={}
 for name in names:
  raw=(a.setting/name).read_bytes();hashes[name]=hashlib.sha256(raw).hexdigest();(snapshot/name).write_bytes(raw)
 assert all(sha(a.setting/n)==v for n,v in hashes.items()),'Runtime source drift during capture; regenerate'
 final=a.output/'setting';shutil.copytree(snapshot,final)
 for script,directory in [('stage_domain_runes.py','1-runes'),('stage_3108_acquisition.py','2-strengthen')]:
  stage=a.output/directory
  subprocess.run([sys.executable,str(BASE/script),'--setting',str(final),'--output',str(stage)],check=True)
  for path in stage.iterdir():
   if path.name!='manifest.json':shutil.copy2(path,final/path.name)
 # Unrelated rows and every historical packed node are byte-preserved.
 preservation={}
 for name,key in [('spell.txt','SpellCommonAttribute.ID'),('spell_var.txt','ID'),('spell_progress.txt','SpellID'),('rune.txt','RuneID')]:
  h,rows,e=read_table(snapshot/name);h2,new,e2=read_table(final/name);assert h==h2
  oldc=collections.Counter(tuple(r) for r in rows);newc=collections.Counter(tuple(r) for r in new)
  assert not oldc-newc,(name,'Existing row changed')
  additions=list((newc-oldc).elements());expected={'30221','30222'} if key=='RuneID' else {'3108'}
  assert all(r[h.index(key)] in expected for r in additions),(name,'Unexpected new identity')
  preservation[name]={'preserved_rows':sum(oldc.values()),'added_rows':len(additions)}
 old=(snapshot/'modifier_tree.mdf').read_bytes();new=(final/'modifier_tree.mdf').read_bytes();assert old[12:]==new[12:len(old)];assert len(new)-len(old)==3236
 for n in names:
  if n not in {'spell.txt','spell_var.txt','spell_progress.txt','rune.txt','modifier_tree.mdf'}:assert sha(snapshot/n)==sha(final/n)
 (final/'manifest.json').write_text(json.dumps({'input_hashes':hashes,'profile':'domain-runes-and-minimal3108','nodes':[{'id':struct.unpack_from('<i',old,8)[0]}],'deployed':False,'ws_verified':False}),encoding='utf-8')
 subprocess.run([sys.executable,str(BASE.parent/'validate_candidate.py'),str(final)],check=True)
 assert all(sha(a.setting/n)==v for n,v in hashes.items()),'Runtime source changed; candidate is obsolete'
 report={'source_setting':str(a.setting.resolve()),'input_sha256':hashes,'output_sha256':{p.name:sha(p) for p in final.iterdir()},'preservation':preservation,'mdf_before':struct.unpack_from('<i',old,8)[0],'mdf_after':struct.unpack_from('<i',new,8)[0],'shared_build':False,'deployed':False,'ws_verified':False,'gui_verified':False,'ready_for_window_review':True,'regenerate_after_public_window_return':True}
 (a.output/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps({'candidate':str(final),'nodes':report['mdf_after'],'preservation':preservation}))
if __name__=='__main__':main()
