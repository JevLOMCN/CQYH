from pathlib import Path
import sys
s,dest=map(Path,sys.argv[1:])
assert s.resolve()!=dest.resolve()
dest.mkdir(exist_ok=True,parents=True)
targets={'6418','6387','6388','6385','6905','6907','6883'}
rows=(s/'npc.txt').read_bytes().decode('utf16').splitlines(True)
assert rows[0].split('\t')[17:19]==['AIData','AIDataID']
assert any(x.split('\t')[1]=='9700' for x in (s/'new_ai.txt').read_bytes().decode('utf16').splitlines() if '\t' in x)
for j,row in enumerate(rows):
 a=row.split('\t')
 if len(a)>19 and a[3] in targets:
  targets.remove(a[3])
  a[17:19]=['9700','0']
  rows[j]='\t'.join(a)
assert not targets,targets
(dest/'npc.txt').write_bytes(''.join(rows).encode('utf16'))
