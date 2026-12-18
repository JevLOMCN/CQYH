from pathlib import Path
import sys
s,dest=map(Path,sys.argv[1:])
assert s.resolve()!=dest.resolve()
dest.mkdir(parents=True,exist_ok=True)
(dest/'ws_tomb.txt').write_text('# WS_TOMB_V1\n30 60 90 5 100000 16\n',encoding='ascii')
b=(s/'aura.txt').read_bytes();a=b.decode('utf16').splitlines()
template=next(l for l in a if l.split('\t')[32]=='2230')
out=[]
for id,name in enumerate(['灵能之血','灵能之甲','灵能之胄','封灵之力','怨灵缠身'],2596):
 t=dict(zip(a[0].split('\t'),template.split('\t')))
 assert not any(l.split('\t')[32]==str(id) for l in a if len(l.split('\t'))>32)
 attrs=dict(Index=f'CQ_Skill_Map.{id}',TemplateID=id,BuffName=name,Group=2600 if id==2600 else 2596,Duration=20000 if id==2600 else 600000,Interval=3000 if id==2600 else 10000,Category=2 if id==2600 else 1,HiddenToClient=0,OnAppendID=0,OnTimeupID=0,MaxStackCount=2 if id==2599 else 1)
 assert set(attrs)<=set(t),set(attrs)-set(t)
 out.append('\t'.join(str(attrs.get(k,v)) for k,v in zip(a[0].split('\t'),template.split('\t'))))
assert b.endswith('\r\n'.encode('utf-16le'))
(dest/'aura.txt').write_bytes(b+('\r\n'.join(out)+'\r\n').encode('utf-16le'))
print(dest)

