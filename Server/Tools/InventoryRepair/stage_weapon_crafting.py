from audit_weapon_crafting import *
import hashlib
GROUPS=[[22,30,25,32,26,37,48],[23,46,28,33,29,39,50],[24,47,27,31,44,38,49],[55,61,56,57,58,81,82],[76,74,77,78,79,59,60],[105,104,106,107,108,110,111],[205,204,206,207,208,210,211]]
CLASSES=[0,1,4,2,3,5,6]
CLASSNAMES=['clsWarrior','clsMage','clsTaoist','clsRogue','clsArcher','clsSpear','clsSorcerer']
def main():
 out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
 policy={99900000+n:(CLASSES[g],tier+1,21001+g if g<3 else 21001+g) for g,group in enumerate(GROUPS) for tier,n in enumerate(group)}
 # Material suffix order differs from native classes, but matches GROUPS.
 assert len(policy)==49
 keys=w.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
 header='#pragma once\nnamespace cqyh::weapon_craft {\nstruct Rule { int cls=-1,tier=0,stone=0; };\ninline Rule Find(int id) { switch(id) {\n'
 for id,(cls,tier,stone) in policy.items():header+=f'case {id}: return {{{cls},{tier},{stone}}};\n'
 header+='default:return {}; } }\ninline int SocketCost(int tier,int hole){return tier*(hole+1)*10;}\ninline int TransferStones(int tier){return tier*1500;}\ninline int TransferGold(int tier){return tier*10000000;}\n}\n'
 (R/'Server/NewServer/inc/gameworld/ws_weapon_craft_policy.h').write_text(header,encoding='utf-8')
 sources={'server':Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting/item_armor.txt'),'repo':R/'Server/NewServer/bin/commonconfig/setting/item_armor.txt','client':Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/item_armor.txt'),'client_fast':Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/item_armor_fast.txt')}
 manifest=[]
 for kind,p in sources.items():
  if not p.exists():continue
  raw=p.read_bytes();t,e,mode=w.source_text(raw,keys);lines=t.splitlines(keepends=True);h=lines[0].rstrip('\r\n').split('\t');seen=set();changes=[]
  for i,line in enumerate(lines[1:],1):
   a=line.rstrip('\r\n').split('\t')
   if len(a)!=len(h):continue
   r=dict(zip(h,a));id=int(r.get('ID','0')) if r.get('ID','').isdigit() else 0
   if id not in policy:continue
   cls,tier,stone=policy[id];seen.add(id)
   update={'CanSocket':'1','FirstSocketCost':str(10*tier),'SecondSocketCost':str(20*tier),'SecondRuneCostMax':'12000000'}
   if kind in ('server','repo'):update.update(SocketCountMaxNew='3',SocketCountMax='3',SecondRuneCostMin='12000000')
   else:update.update(SocketCountMax='3',ThirdSocketCost=str(30*tier),CanCarve='1',CanSpecialSoul='1',CanRuneInherit='1',RuneClassType=CLASSNAMES[CLASSES.index(cls)],SocketClassType=CLASSNAMES[CLASSES.index(cls)])
   changed={k:[r[k],v] for k,v in update.items() if k in h and r[k]!=v}
   for k,v in update.items():
    if k in h:a[h.index(k)]=v
   if kind.startswith('client'):
    desc=r.get('Description','');tag=f'\\n【强化耗材】打孔：打孔石{10*tier}/{20*tier}/{30*tier}个；雕色按孔色表×{tier}；铭文传承：本职业非绑定铭文石{1500*tier}个、金币{10000000*tier}；目标需双铭文开启。'
    if tag not in desc:a[h.index('Description')]=desc+tag
   lines[i]='\t'.join(a)+('\r\n' if line.endswith('\r\n') else '\n');changes.append({'id':id,'name':r['Name'],'tier':tier,'class':cls,'fields':changed})
  assert seen==set(policy),(kind,sorted(set(policy)-seen))
  plain=''.join(lines).encode(e)
  if mode=='ws-positional':
   inverse=[bytes(row.index(i) for i in range(256)) for row in keys];data=w.decrypt(plain,inverse);assert w.decrypt(data,keys)==plain
  else:data=plain
  dest=out/kind/p.name;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(data)
  manifest.append({'kind':kind,'source':str(p),'candidate':str(dest),'before':hashlib.sha256(raw).hexdigest(),'after':hashlib.sha256(data).hexdigest(),'changes':changes})
 (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
 print('STAGED',[(x['kind'],len(x['changes'])) for x in manifest])
if __name__=='__main__':main()
