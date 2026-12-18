"""Fail-closed validation for this generator's literal-only character nodes.

The production-method C++ fixture separately executes the unmodified actual
_CheckNode/_CheckConditionNode. This guard is also mandatory during generation.
"""
import struct,re
def validate_generated_nodes(raw,first):
 tag,version,count=struct.unpack_from('<IIi',raw);stride=3236
 assert tag==0x46434b4d and version==4 and len(raw)==12+count*stride
 assert count==first+4
 expected=[(2,(18,10000,0)),(2,(19,10000,0)),(71,(0,0,0)),(84,(0,0,0))]
 decoded=[]
 for i in range(first,count):
  at=12+i*stride;typ,parent,yes,no,next,key=struct.unpack_from('<6i',raw,at)
  # Current production function table: B/071/084 all exist and Rollback=TRUE.
  # A rollback function cannot appear as a condition subtree.
  assert typ==0 and key in[2,71,84] and yes==0 and no==0
  assert all(0<=n<count for n in[parent,yes,no,next])
  assert all(n==0 or n>=first for n in[parent,yes,no,next])
  name=raw[at+24:at+152];assert b'\0'in name
  params=[]
  for j in range(3):
   off=at+152+j*1028;x=struct.unpack_from('<i',raw,off)[0];buf=raw[off+4:off+1028]
   assert 0<=x<5 and x==0,('nXType',i,j,x)
   assert b'\0'in buf
   literal=buf.split(b'\0',1)[0].decode('ascii');assert re.fullmatch(r'[+-]?\d+',literal)
   value=int(literal);assert -2147483648<=value<=2147483647;params.append(value)
  assert (key,tuple(params))==expected[i-first]
  decoded.append({'index':i,'key':key,'params':params,'next':next})
 for root in range(first,count):
  seen=set();i=root
  while i:
   assert i not in seen,('cycle',root,i);seen.add(i)
   node=decoded[i-first];assert node['next']!=root
   i=node['next']
 return decoded
