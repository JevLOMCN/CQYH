"""Complete reachable WS gem definitions; preserve unrelated native data."""
from audit_weapon_crafting import *
import hashlib
def main():
 out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True);keys=w.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
 S=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting');CL=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config')
 items={r['ID'] for r in load(S/'item.txt',keys)[1] if r.get('ID','').isdigit()}
 cs={r['TemplateID']:r for r in load(CL/'soul.txt',keys)[1] if r.get('TemplateID','').isdigit()}
 ca={r['AttributeID']:r for r in load(CL/'attribute.txt',keys)[1] if r.get('AttributeID','').isdigit()}
 reachable={id:r for id,r in cs.items() if id in items};unreachable={id:r for id,r in cs.items() if id not in items}
 baseSoul={r['TemplateID']:r for r in load(S/'soul.txt',keys)[1] if r.get('TemplateID','').isdigit()}
 nativeAttrs={r['AttributeID']:r for r in load(S/'attribute.txt',keys)[1] if r.get('AttributeID','').isdigit()}
 attrIds={r['AttrID'] for r in reachable.values()};needed={id:ca[id] for id in attrIds if id not in nativeAttrs}
 assert all(r['Key']=='cmi_A' and r['Param1'] in ('catMaxStabAtk','catMaxArcheryAtk') for r in needed.values())
 for id in attrIds&nativeAttrs.keys():
  if id in ca:
   assert all((nativeAttrs[id].get(k) or '0')==(ca[id].get(k) or '0') for k in ('Key','Param1','Param2','Param3')),(id,nativeAttrs[id],ca[id])
 manifest=[]
 for kind,root in [('server',S),('repo',R/'Server/NewServer/bin/commonconfig/setting')]:
  for name in ['soul.txt','attribute.txt']:
   p=root/name;raw=p.read_bytes();text,e=w.decode_text(raw);lines=text.splitlines(keepends=True);h=lines[0].rstrip('\r\n').split('\t');key='TemplateID' if name=='soul.txt' else 'AttributeID';seen=set();changes=[]
   for i,line in enumerate(lines[1:],1):
    values=line.rstrip('\r\n').split('\t')
    if len(values)!=len(h):continue
    r=dict(zip(h,values));id=r[key];seen.add(id)
    if name=='soul.txt' and id in reachable:
     fields={k:reachable[id][k] for k in ('AttrID','MatchSocket') if r[k]!=reachable[id][k]}
     if fields:
      changes.append({'id':id,'changed':{k:[r[k],v] for k,v in fields.items()}})
      for k,v in fields.items():values[h.index(k)]=v
      lines[i]='\t'.join(values)+('\r\n' if line.endswith('\r\n') else '\n')
   added=[]
   candidates=reachable if name=='soul.txt' else needed
   for id,r in sorted(candidates.items(),key=lambda v:int(v[0])):
    if id in seen:continue
    if name=='soul.txt':
     r=r.copy();level=int(r.get('SoulLevel') or '1');sample=next((v for v in baseSoul.values() if v.get('SoulLevel')==str(level)),None)
     r.update(PriceValue=sample['PriceValue'] if sample else '1',UpgradeSoulID='0')
    row={k:r.get(k) or ('0' if k not in ('Tip','WeatherCond','DaytimeCond') else '') for k in h}
    if not lines[-1].endswith('\n'):lines[-1]+='\r\n'
    lines.append('\t'.join(row[k] for k in h)+'\r\n');added.append(id)
   target=out/kind/name;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(''.join(lines).encode(e))
   manifest.append({'kind':kind,'source':str(p),'candidate':str(target),'before':hashlib.sha256(raw).hexdigest(),'after':hashlib.sha256(target.read_bytes()).hexdigest(),'added':added,'changes':changes})
 (out/'manifest.json').write_text(json.dumps({'files':manifest,'unreachable_client_rows':unreachable},ensure_ascii=False,indent=2),encoding='utf-8')
 print([(r['kind'],Path(r['source']).name,len(r['added']),len(r['changes'])) for r in manifest])
if __name__=='__main__':main()
