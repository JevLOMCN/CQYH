"""Lossless staged repair: consume a prepared spear attack at its real emission.

No live writes. Invoke with the current deployed setting directory and a new
output directory; retain source hashes and exact changed fields/MDF offsets.
"""
from pathlib import Path
import argparse,hashlib,json,struct

CHILDREN={1602:(1208,12080),1603:(1210,12100),1604:(1210,12101),1607:(1215,12080)}
sha=lambda b:hashlib.sha256(b).hexdigest()

def stage(setting:Path,out:Path):
 out.mkdir(parents=True,exist_ok=True)
 source=(setting/'spell.txt').read_bytes();encoding='utf-16' if source.startswith(b'\xff\xfe') else ('utf-8-sig' if source.startswith(b'\xef\xbb\xbf') else 'gb18030')
 text=source.decode(encoding);assert text.encode(encoding)==source
 lines=text.splitlines(keepends=True);header=lines[0].rstrip('\r\n').split('\t');ix=lambda k:header.index('SpellCommonAttribute.'+k)
 original=(setting/'modifier_tree.mdf').read_bytes();blob=bytearray(original);tag,version,count=struct.unpack_from('<IIi',blob);assert (tag,version)==(0x46434b4d,4) and len(blob)==12+count*3236
 changed=[];seen=set();offsets=[]
 for i,line in enumerate(lines):
  tail='\r\n' if line.endswith('\r\n') else ('\n' if line.endswith('\n') else '');cells=(line[:-len(tail)] if tail else line).split('\t')
  if len(cells)!=len(header) or not cells[ix('ID')].isdigit():continue
  sid=int(cells[ix('ID')]);
  if sid not in CHILDREN:continue
  rune=int(cells[ix('RuneSlotID')] or 0);node=int(cells[ix('OnCast')]);damage=int(cells[ix('OnExCast1')]);assert node>0 and damage>0 and node!=damage
  at=12+node*3236;kind,parent,yes,no,nxt,key=struct.unpack_from('<6i',blob,at)
  assert (kind,parent,yes,no,nxt,key)==(0,0,0,0,0,268),(sid,rune,node)
  xtype=struct.unpack_from('<i',blob,at+152)[0];family=blob[at+156:at+1180].split(b'\0')[0];assert xtype==0 and family==str(sid).encode()
  assert cells[ix('SwitchSpell')]==str(CHILDREN[sid][0])
  assert (sid,rune) not in seen;seen.add((sid,rune))
  # Return-false (for example a blocked Cloud landing) does not emit damage.
  struct.pack_into('<i',blob,at+8,damage);offsets.append(at+8)
  cells[ix('OnExCast1')]=str(node);cells[ix('OnCast')]='0';lines[i]='\t'.join(cells)+tail
  changed.append(dict(id=sid,rune=rune,consume_node=node,damage_node=damage,mark=CHILDREN[sid][1]))
 assert seen=={(sid,rune) for sid in (1602,1603,1604) for rune in range(4)}|{(1607,0)},seen
 # Each modified node must have been exclusive to the moved OnCast binding.
 for item in changed:
  references=0
  for line in text.splitlines()[1:]:
   r=line.split('\t')
   if len(r)==len(header):
    references+=sum(r[j]==str(item['consume_node']) for j,k in enumerate(header) if k.startswith('SpellCommonAttribute.') and (k.split('.')[-1].startswith('On') or k.endswith('CasterCheckNode')))
  assert references==1,(item,references)
 allowed={v+j for v in offsets for j in range(4)};assert all(a==b or i in allowed for i,(a,b) in enumerate(zip(original,blob)))
 candidate=''.join(lines).encode(encoding)
 (out/'spell.before.txt').write_bytes(source);(out/'modifier_tree.before.mdf').write_bytes(original)
 (out/'spell.txt').write_bytes(candidate);(out/'modifier_tree.mdf').write_bytes(blob)
 report=dict(changes=changed,node_count=count,node_count_unchanged=True,input_sha256={'spell.txt':sha(source),'modifier_tree.mdf':sha(original)},output_sha256={'spell.txt':sha(candidate),'modifier_tree.mdf':sha(blob)},gui_verified=False,user_will_verify=True)
 (out/'staged.json').write_text(json.dumps(report,indent=2),encoding='utf8');print(json.dumps(report,indent=2));return report

if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();stage(a.setting,a.output)
