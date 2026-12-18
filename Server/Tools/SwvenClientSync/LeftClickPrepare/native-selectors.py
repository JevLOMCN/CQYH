from pathlib import Path
import struct,sys,json
sys.path.insert(0,'D:/1.05/compat-audit-20261208/gold-exchange/pydeps')
from capstone import *
from capstone.x86 import *
ROOT=Path(__file__).resolve().parent;P=Path('D:/1.05/compat-audit-20261210/swven-login/run7')
t=(P/'MMOGame-Win64-Shipping.exe.text.bin').read_bytes();r=(P/'MMOGame-Win64-Shipping.exe.rdata.bin').read_bytes();m=Cs(CS_ARCH_X86,CS_MODE_64);m.detail=True
def code(at,size):return list(m.disasm(t[at-4096:at-4096+size],0x140000000+at))
def vt(at,size):
 for i in code(at,size):
  if i.mnemonic=='lea' and i.operands[0].type==X86_OP_REG and i.operands[1].type==X86_OP_MEM and i.operands[1].mem.base==X86_REG_RIP:
   value=i.address+i.size+i.operands[1].mem.disp-0x140000000
   if value>=0x1931000:return value
 raise AssertionError(hex(at))
out=[]
for classid in range(7):
 entry=struct.unpack_from('<I',t,0x11c59d8-4096+classid*4)[0]
 end=next((i.address-0x140000000 for i in code(entry,90) if i.mnemonic=='jmp'),entry+60)
 try:table=vt(entry,end-entry)
 except AssertionError:
  calls=[i.operands[0].imm-0x140000000 for i in code(entry,end-entry) if i.mnemonic=='call' and i.operands[0].type==X86_OP_IMM]
  table=vt(calls[-1],80)
 methods=[struct.unpack_from('<Q',r,table-0x1931000+n*8)[0]-0x140000000 for n in range(19)]
 row={'class_id':classid,'factory_entry':hex(entry),'vtable':hex(table),'selector':hex(methods[4]),'methods':[hex(x) for x in methods]};out.append(row)
 print(row)
 at=methods[4];end=t.find(b'\xcc\xcc',at-4096)+4096
 for i in code(at,min(end-at,5000)):print(hex(i.address-0x140000000),i.mnemonic,i.op_str)
 print('INITIALIZER')
 for i in code(methods[2],min(t.find(b'\xcc\xcc',methods[2]-4096)+4096-methods[2],1000)):print(hex(i.address-0x140000000),i.mnemonic,i.op_str)
 wanted={1030,2530,3000,1530,2040,2041,1200,3200,3201,3217,*range(1430,1438),1450,1451,*range(1600,1605),1607}
 pending=[methods[2],methods[3],methods[4]];visited=set();refs=[]
 while pending:
  fn=pending.pop()
  if fn in visited or not 0x11c3a00<=fn<0x11cb000:continue
  visited.add(fn);end=t.find(b'\xcc\xcc',fn-4096)+4096
  for i in code(fn,min(end-fn,5000)):
   if i.mnemonic=='call' and i.operands[0].type==X86_OP_IMM:pending.append(i.operands[0].imm-0x140000000)
   for o in i.operands:
    if o.type==X86_OP_IMM and o.imm in wanted:refs.append({'address':hex(i.address-0x140000000),'id':o.imm,'instruction':i.mnemonic+' '+i.op_str})
 row['selector_callgraph_functions']=[hex(x) for x in sorted(visited)];row['known_spell_references']=refs
(ROOT/'SELECTORS.json').write_text(json.dumps(out,indent=2)+'\n','utf-8')
