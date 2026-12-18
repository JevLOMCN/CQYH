"""Generate isolated WS island monster impact corrections. No live writes."""
from pathlib import Path
import hashlib,json,sys
here=Path(__file__).resolve().parent
src=Path(sys.argv[1]) if len(sys.argv)>1 else Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting/spell.txt')
out=here/'cast-candidate'
out.mkdir(exist_ok=True)
target=out/'spell.txt'
assert target.resolve()!=src.resolve()
blob=src.read_bytes()
assert blob.startswith(b'\xff\xfe')
lines=blob.decode('utf-16').splitlines(keepends=True)
header=lines[0].rstrip('\r\n').split('\t')
def ix(k):return header.index('SpellCommonAttribute.'+k)
def update(raw):
 result=[];seen=set();changes={}
 for line in raw:
  plain=line.rstrip('\r\n');a=plain.split('\t')
  if len(a)<=ix('ID') or not a[ix('ID')].isdigit():
   result.append(line);continue
  spell=int(a[ix('ID')])
  if spell in wanted:
   assert spell not in seen
   seen.add(spell)
   def ensure(k,val):
    old=int(a[ix(k)] or 0)
    if old==0:
     changes.setdefault(spell,{})[k]=[old,val]
     a[ix(k)]=str(val)
   if spell in missing:
    assert not any(int(a[ix('OnExCast'+str(j))] or '0') for j in range(1,6))
    assert int(a[ix('RangeType')])==(7 if spell==4033 else 0)
    # Same dispatch as ws_boss_fields.inc; preserve projectile speed and client sequence.
    ensure('OnCast',103 if spell==4033 else 105)
   if spell==4337:ensure('MaxTargetCount',1)
   if spell==5191:
    ensure('MaxDistance',256);ensure('MaxGrids',2)
   if spell==5591:
    ensure('MaxDistance',int(a[ix('MaxGrids')])*128)
   assert all(int(a[ix(k)] or 0)>0 for k in ('OnCast','MaxDistance','MaxGrids','MaxTargetCount','TargetObjectType','AttackType')),(spell,a[0])
  result.append('\t'.join(a)+line[len(plain):])
 assert seen==wanted
 return result,changes
missing={4033,4038,4316,4317,4330,4337}
wanted=missing|{5191,5194,5591,4032,4037,4035,5489,4331,4318,3670,3792}
new,changes=update(lines)
assert update(new)==(new,{})
assert all(a==b or int(a.split('\t')[ix('ID')]) in changes for a,b in zip(lines,new,strict=True))
target.write_bytes(''.join(new).encode('utf-16'))
assert target.read_bytes().decode('utf-16').splitlines(keepends=True)==new
meta={'sha_before':hashlib.sha256(blob).hexdigest(),'sha_after':hashlib.sha256(target.read_bytes()).hexdigest(),'changes':changes,'skills_checked':len(wanted)}
(out/'diff.json').write_text(json.dumps(meta,indent=2))
print(meta)

