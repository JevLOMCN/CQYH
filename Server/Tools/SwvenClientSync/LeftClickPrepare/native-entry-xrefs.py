from pathlib import Path
import struct,sys
sys.path.insert(0,'D:/1.05/compat-audit-20261208/gold-exchange/pydeps')
from capstone import *
p=Path('D:/1.05/compat-audit-20261210/swven-login/run7')
t=(p/'MMOGame-Win64-Shipping.exe.text.bin').read_bytes();r=(p/'MMOGame-Win64-Shipping.exe.rdata.bin').read_bytes()
m=Cs(CS_ARCH_X86,CS_MODE_64)
targets={}
for name in ['UMMOActorexecGetNormalAttackAbility','UMMOPlayerControllerexecRequestSwitchSpell']:
    pos=r.find(name.encode());print('NAME',name,hex(pos+0x1931000));
    if pos>=0:targets[pos+0x1931000]=name
for pos in range(len(t)-7):
    if t[pos] in [0x48,0x4c] and t[pos+1]==0x8d and t[pos+2]&0xc7==5:
        target=0x1000+pos+7+struct.unpack_from('<i',t,pos+3)[0]
        if target in targets:
            print('XREF',targets[target],hex(0x1000+pos))
            for i in m.disasm(t[pos-10:pos+100],0x140001000+pos-10):print(hex(i.address-0x140000000),i.mnemonic,i.op_str)
print('LOCAL PREPLAY CALLERS')
for pos,b in enumerate(t[:-5]):
    if b==0xe8 and pos+0x1000+5+struct.unpack_from('<i',t,pos+1)[0]==0xad1930:
        print('CALL',hex(pos+0x1000))
        for i in m.disasm(t[pos-35:pos+16],0x140001000+pos-35):print(hex(i.address-0x140000000),i.mnemonic,i.op_str)
