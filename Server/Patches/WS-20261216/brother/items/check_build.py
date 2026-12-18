from pathlib import Path
home=Path(__file__).resolve().parent
root=home.parents[4]
src=root/'Server/NewServer/src/gameworld'
b=home/'offline'
b.mkdir(exist_ok=True)
p=Path('D:/1.05/compat-audit-20261216/rain')
cmd=(p/'both.cmd').read_text().split('cl @"')[0]
api='namespace cqyh::brother{bool Same(CRole*,CRole*);bool CreditWine(CRole*,CRole*);int Members(CRole*);int Total(CRole*);}\n'
for rel in ['object/ws_chapter_npc.cpp','item/item_bag.cpp']:
 f=src/rel
 blob=f.read_bytes()
 if rel.startswith('object/'):
  blob+=('\n'+api+'#include "ws_brother_command.inc"\n').encode()
 else:
  blob=blob.replace(b'INT32 CItemBag::UseItem(',('#include "team.h"\n'+api+'INT32 CItemBag::UseItem(').encode()).replace(b'#include "ws_isles_item.inc"',b'#include "ws_isles_item.inc"\n#include "ws_brother_wine.inc"')
 (b/f.name).write_bytes(blob)
 opts=(p/'quest_list.rsp').read_text().split('/Fo"')[0]
 rsp=f'/I"{home}" /I"{f.parent}" /I"{src}/object" '+opts+f'/Fo"{b/f.stem}.obj" /Fd"{b/f.stem}.pdb" "{b/f.name}"'
 (b/(f.stem+'.rsp')).write_text(rsp)
 cmd+=f'cl @"{b/f.stem}.rsp" >"{b/f.stem}.log" 2>&1\n'
(b/'build.cmd').write_text(cmd)
