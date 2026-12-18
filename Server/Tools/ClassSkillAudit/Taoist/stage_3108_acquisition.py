"""Restore3108 identity/progression and user-authorized minimal effect variables.

The shipped OnEquip27252 belongs to a different graph and is NOT a native node.
User explicitly authorized a minimal value when no further config exists:
flat1/2/3/4 on registered Beast primary attacks, implemented in the isolated TU.
"""
from pathlib import Path
import argparse,json,hashlib,csv,io,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import crypto
from native_config import read_table,write_table
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(exist_ok=True)
 client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config');keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
 def rows(name):
  text,_,_=crypto.source_text((client/name).read_bytes(),keys);return list(csv.DictReader(io.StringIO(text),delimiter='\t'))
 roots=rows('spell.txt');root=next(r for r in roots if r['SpellCommonAttribute.ID']=='3108');base=next(r for r in roots if r['SpellCommonAttribute.ID']=='3008' and r['SpellCommonAttribute.RuneSlotID']=='0')
 assert base['SpellCommonAttribute.StrengthenSpellID']=='3108' and root['SpellCommonAttribute.OnEquip']=='27252'
 assert not [r for r in rows('spell_var.txt') if r['ID']=='3108'],'New effect variables appeared; inspect before staging'
 progress=[r for r in rows('spell_progress.txt') if r['SpellID']=='3108'];assert sorted(int(r['Level']) for r in progress)==list(range(4));assert all(r['RequireLevel']=='45' for r in progress)
 h,rs,e=read_table(a.setting/'spell.txt');assert not any(r[h.index('SpellCommonAttribute.ID')]=='3108' for r in rs if len(r)>=len(h))
 d={k:root.get(k,'0') or '0' for k in h};removed={}
 for k in h:
  if k.startswith('SpellCommonAttribute.') and k.split('.')[-1].startswith(('On','Before','After')):
   if d[k]!='0':removed[k]=d[k]
   d[k]='0'
 d['SpellCommonAttribute.RequireLevel']='45';rs.append([d[k] for k in h]);write_table(a.output/'spell.txt',h,rs,e)
 h,rs,e=read_table(a.setting/'spell_var.txt');assert not any(r[h.index('ID')]=='3108' for r in rs if len(r)>=len(h))
 for i in range(4):
  d={k:'' for k in h};d.update(ID='3108',RuneSlotID='0',Level=str(i),Variable1='X1',Value1=str(i+1));rs.append([d[k] for k in h])
 write_table(a.output/'spell_var.txt',h,rs,e)
 h,rs,e=read_table(a.setting/'spell_progress.txt');assert not any(r[h.index('SpellID')]=='3108' for r in rs if len(r)>=len(h))
 for r in progress:rs.append([r.get(k,'') for k in h])
 write_table(a.output/'spell_progress.txt',h,rs,e)
 manifest={'input_sha256':{n:sha(a.setting/n) for n in ('spell.txt','spell_var.txt','spell_progress.txt')},'client_sha256':{n:sha(client/n) for n in ('spell.txt','spell_var.txt','spell_progress.txt')},'restored_root':3108,'parent':3008,'class_mask':16,'progression':progress,'removed_foreign_graph':removed,'deployment_ready':False,'basis':'User explicitly requested a minimal value after missing original config was confirmed. Temporary flat1/2/3/4, not official restoration. Learned3108 plus learned3008, registered same-scene living Beast primary attacks only. No Skeleton/Moon/area/death effects. Normal45-level career learning/saving path. Existing native AddSpellPts ignores practice points and progresses by level gate; actual3108 progression rows all require45, so normal career synchronization reaches rank3 at45. No custom XP hook or new learning opcode. Existing pet ABI does not distinguish3019 and3008 origin for identical9291/type1; if both roots and3108 are learned, shared Beast primary can receive the minimal flat. No invented provenance persistence. Pow is ranking power, not damage. OnEquip27252 is not copied as native node ID. Candidate TU required; runtime/build/WS window not owned.','ws_verified':False,'gui_verified':False}
 (a.output/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(a.output)
if __name__=='__main__':main()
