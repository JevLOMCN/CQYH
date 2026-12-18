from pathlib import Path
import sys,json,hashlib
R=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(R/'Server/Tools/WsSettingsSync'))
import ws_settings_sync as w
TARGET={351:'太阳水',352:'强效太阳水',353:'疗伤药',354:'万年雪霜'}
def main():
 out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
 keys=w.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
 paths={'repo':R/'Server/NewServer/bin/commonconfig/setting/item.txt','server':Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting/item.txt'),'client':Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/item.txt'),'client_fast':Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/item_fast.txt')}
 records=[]
 for kind,p in paths.items():
  raw=p.read_bytes();text,enc,mode=w.source_text(raw,keys);lines=text.splitlines(keepends=True);h=lines[0].rstrip('\r\n').split('\t');found=set();changes=[]
  for n,line in enumerate(lines[1:],1):
   fields=line.rstrip('\r\n').split('\t')
   if len(fields)!=len(h):continue
   row=dict(zip(h,fields));id=int(row['ID']) if row.get('ID','').isdigit() else 0
   if id not in TARGET:continue
   assert row['Name']==TARGET[id],(kind,id,row['Name']);found.add(id)
   update={'Dur':'1','SelfCoolDown':'1000','GroupCoolDown':'103-1000;'}
   for key,value in update.items():fields[h.index(key)]=value
   lines[n]='\t'.join(fields)+('\r\n' if line.endswith('\r\n') else '\n');changes.append({'id':id,'name':row['Name'],'before':{k:row[k] for k in update},'after':update})
  assert found==set(TARGET),(kind,found)
  plain=''.join(lines).encode(enc);data=plain
  if mode=='ws-positional':
   inverse=[bytes(row.index(i) for i in range(256)) for row in keys];data=w.decrypt(plain,inverse);assert w.decrypt(data,keys)==plain
  dest=out/kind/p.name;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(data)
  decoded,*_=w.source_text(data,keys);assert decoded==''.join(lines)
  records.append({'kind':kind,'source':str(p),'candidate':str(dest),'before':hashlib.sha256(raw).hexdigest(),'after':hashlib.sha256(data).hexdigest(),'changes':changes})
 (out/'potions.json').write_text(json.dumps(records,ensure_ascii=False,indent=2),encoding='utf8');print('staged four medicines in four profiles; quantity cap 1, self/group cooldown 1000ms')
if __name__=='__main__':main()
