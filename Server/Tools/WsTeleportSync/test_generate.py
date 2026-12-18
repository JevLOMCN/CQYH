"""Exercise source-bound portal joins; never use player position as a resolver."""
from pathlib import Path
import hashlib,json,struct,subprocess,tempfile
SCRIPT=Path(__file__).with_name('generate.cjs')
def run(root,records,source=(0,0,0),target=(100,100,0),exported=3,hash_ok=True):
 gmi=root/'gmi.upk';gmi.write_bytes(b'portal fixture')
 h=hashlib.sha256(gmi.read_bytes()).hexdigest().upper()
 log=(f'SOURCE_SHA256={h if hash_ok else "0"*64}\n'
      'PROP ExportMaps value=[0] ServerID=187, Level=1, MapDisplayName=A, MapName=From,\n'
      '[1] ServerID=189, Level=1, MapDisplayName=B, MapName=To,\n'
      'PROP TeleportLinks value=\n'
      f'srcLinkID=4, FromMapName=From, ToMapName=To, From=ServerID={exported}, Name=Origin, DisplayName=A, Location=X:{source[0]},Y:{source[1]},Z:{source[2]}, '
      f'To=ServerID=1, Name=Destination, DisplayName=B, Location=X:{target[0]},Y:{target[1]},Z:{target[2]}\n')
 (root/'export.log').write_text(log,encoding='utf8');(root/'native.bin').write_bytes(struct.pack('<i',len(records))+b''.join(struct.pack('<12i',*r) for r in records))
 p=subprocess.run(['node',str(SCRIPT),str(root/'export.log'),str(root/'native.bin'),str(gmi),str(root/'out')],capture_output=True,text=True)
 return p,json.loads((root/'out/ws-teleport-link-map-report.json').read_text(encoding='utf8')) if p.returncode==0 else None
def main():
 checks=0
 # The native destination is 131072/141.42 cm after old-to-native conversion.
 base=[4,187,393216,131072*1024,0,0,189,131072*1024,round(141.42*1024),0,0,0]
 cases=[('renumbered',[base],{},True),('original',[base],{'exported':4},True),
        ('source mismatch',[base],{'source':(1000,1000,0)},False),
        ('destination mismatch',[base],{'target':(1000,1000,0)},False),
        ('source height',[base],{'source':(0,0,3)},False),
        ('destination height',[base],{'target':(100,100,3)},False),
        ('wrong destination map',[base[:6]+[190]+base[7:]],{},False),
        ('wrong source map',[[4,188]+base[2:]],{},False),
        ('ambiguous', [base,[5]+base[1:]],{},False),
        ('empty native',[],{},False)]
 for label,records,kwargs,accepted in cases:
  with tempfile.TemporaryDirectory() as d:
   p,r=run(Path(d),records,**kwargs);assert p.returncode==0,(label,p.stderr)
   assert bool(r['verified'])==accepted,(label,r)
   if accepted:assert r['verified'][0]['orig']==4 and r['verified'][0]['link']==4
   if label=='ambiguous':assert r['rejected'][0]['reason']=='ambiguous geometry identity'
   checks+=1
 with tempfile.TemporaryDirectory() as d:
  p,r=run(Path(d),[base],hash_ok=False);assert p.returncode!=0 and r is None;checks+=1
 print(f'{checks} portal identity, geometry, ambiguity and provenance checks passed')
if __name__=='__main__':main()
