from pathlib import Path
import sys,csv,io,json
R=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(R/'Server/Tools/WsSettingsSync'))
import ws_settings_sync as w
WEAPONS=[['井中月','命运之刃','裁决之杖','怒斩','屠龙','开天','城主开天'],['血饮','命运之杖','骨玉','龙牙','嗜魂法杖','镇天','城主镇天'],['无极棍','命运之幡','龙纹剑','逍遥扇','倚天剑','玄天','城主玄天'],['赤影','命运之刺','龙爪手','霜影','黯灭轮','焚天','城主焚天'],['沉锋','命运之弓','猎首','血染','擎龙','破天','城主破天'],['青虹','命运之矛','虎咆','横江','龙炎','惊天','城主惊天'],['明心','命运之桠','龙翼','明王','轮回','吞天','城主吞天']]
def load(p,keys):
 t,e,mode=w.source_text(p.read_bytes(),keys);rr=list(csv.reader(io.StringIO(t),delimiter='\t'));h=rr[0]
 return h,[dict(zip(h,r)) for r in rr[1:] if len(r)==len(h)],e,mode
def main():
 out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
 keys=w.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
 paths={'server':Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting/item_armor.txt'),'client':Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/item_armor.txt'),'client_fast':Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/item_armor_fast.txt')}
 result={}
 for kind,p in paths.items():
  if not p.exists():continue
  h,rs,e,mode=load(p,keys)
  names={n for group in WEAPONS for n in group}|{'骨玉权杖'}
  found=[r for r in rs if any(v in names for v in r.values())]
  fields=[k for k in h if any(s in k.lower() for s in ('socket','carve','soul','rune','inherit'))]
  result[kind]={'path':str(p),'encoding':e,'mode':mode,'fields':fields,'weapons':found}
  print(kind,'rows',len(found),'fields',fields)
  for r in found:print(r.get('TemplateID'),r.get('Name'),r.get('DisplayName'),{k:r[k] for k in fields})
 (out/'audit.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
if __name__=='__main__':main()
