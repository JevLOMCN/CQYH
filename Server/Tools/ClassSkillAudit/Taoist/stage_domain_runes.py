"""Append only the Domain area bullet node; keep all foreign records intact."""
from pathlib import Path
import argparse,json,hashlib,sys,csv,io
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from native_config import read_table,write_table,Modifiers
from catalog import crypto
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(exist_ok=True)
 ref=Path('D:/TLCY/天龙传永/游戏数据/Database/System/技能数据/Buff数据/30225-通灵.txt')
 data=json.loads(ref.read_text(encoding='utf-8-sig'));assert data['Buff编号']==30225 and data['Buff效果']==12
 flats=data['伤害增减基数'];rates=[round(v*10000) for v in data['伤害增减系数']];assert len(flats)==len(rates)==4
 tree=Modifiers(a.setting/'modifier_tree.mdf');node=tree.node(1,1,((1,'X1'),(2,'X2'),0),'Taoist_Domain_Area')
 tree.write(a.output/'modifier_tree.mdf')
 header=['Rank','PoisonFlat','PoisonRate','AreaChancePerPetLevel','AreaFlat','AreaRate','AreaBeforeEffect']
 rows=[[str(i),str(flats[i]),str(rates[i]),'300',str(flats[i]),str(rates[i]),str(node)] for i in range(4)]
 write_table(a.output/'taoist_domain_runes.txt',header,rows,'utf-8')
 client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/rune.txt')
 keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None);text,_,_=crypto.source_text(client.read_bytes(),keys)
 actual=[r for r in csv.DictReader(io.StringIO(text),delimiter='\t') if r['SpellID']=='3022'];assert {(r['RuneID'],r['RuneSlot']) for r in actual}=={('30221','1'),('30222','2')}
 h,rs,e=read_table(a.setting/'rune.txt');existing={r[h.index('RuneID')] for r in rs if len(r)>=len(h)}
 for r in actual:
  assert r['RuneID'] not in existing,'Already integrated; inspect newer baseline'
  d={k:r.get(k,'0') or '0' for k in h};d.update(Class='clsTaoist',RuneName='Spirit Link Seal' if r['RuneSlot']=='1' else 'Heaven Reaching Seal')
  rs.append([d[k] for k in h])
 write_table(a.output/'rune.txt',h,rs,e)
 manifest={'input_sha256':{n:sha(a.setting/n) for n in ('modifier_tree.mdf','rune.txt')},'reference_sha256':{str(ref):sha(ref),str(client):sha(client)},'nodes':tree.added,'changes':['Append one bullet1 node; add private sidecar; restore actualWS30221/30222 rune identities. No spell/var/aura/npc/progress changes. Existing rune rows and weights preserved; new unknown acquisition weights zero, no invented drop/gambling balance.'],
 'reconstruction':{'tongling':'Live registered core pet primary hit against its owner-poisoned ordinary wild NPC only; pre-global/post-defense +flat3/5/7/10 and20%. Area has same reference flat +physical primary coefficient20%, excludes players/pets/elites. No foreign attribute112 or unconditional30 import.',
 'area_probability':'Reference/currentWS specify chance without number. Explicitly reuse existing native pet modifier235:300 basis points per actual pet level, capped7; at level0 disabled. Not asserted official probability.',
 'area_identity':'Dynamic copy of actual core primary attack ID; grid rectangle3, max9, native scanner +DoSingleBullet, X4 private sentinel prevents recursion; no invented skill/template ID. No nested CastInstantSpell, cost or cooldown modification. Filter ordinary wild NPCs before bullet creation. GUI visual still unverified.',
 'tongtian':'CurrentWS root description requires both Skeleton and Beast. Variable description says either; choose stricter both, live same scene/registered. Original native3022r2X1=4/6/8/10 added once after defense to actual30052 and3010 only. No30280, no pet attacks, no dead/foreign/Moon substitutes.'},
 'deployment_ready':False,'reason':'Independent candidate; isolated syntax is not behavior acceptance. Rebase MDF on latest baseline under returned window; review/test proc identity, generic cast callbacks, cooldown preservation and exact geometry before deployment.', 'ws_verified':False,'gui_verified':False}
 (a.output/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(a.output)
if __name__=='__main__':main()
