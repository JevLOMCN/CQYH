from pathlib import Path
import sys
sys.path.insert(0,r'D:\1.05\compat-audit-20261208\gold-exchange\pydeps')
from capstone import *
b=Path(r'D:\1.05\compat-audit-20261210\swven-login\run7\MMOGame-Win64-Shipping.exe.text.bin').read_bytes();m=Cs(CS_ARCH_X86,CS_MODE_64);r=Path(r'D:\1.05\compat-audit-20261211\battle-auth')
expected=bytes.fromhex('f6 c2 01 41 b8 00 00 00 00 b8 00 00 00 00 41 0f 97 c0 f6 c2 04 0f 97 c0');assert b[0x10ec1a0-4096:0x10ec1a0-4096+len(expected)]==expected
for name,s,e in [('ctrl-q-native-branch',0x10bf837,0x10bf8d3),('feature-native-setter',0x10ec1a0,0x10ec1e2)]:
 (r/(name+'.asm.txt')).write_text('\n'.join(f'{i.address:x} {i.mnemonic} {i.op_str}' for i in m.disasm(b[s-4096:e-4096],s)))